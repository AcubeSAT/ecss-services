#include "Helpers/Filesystem.hpp"
#include <filesystem>
#include <fstream>
#include <queue>
#include <system_error>

#include "Helpers/FilepathValidators.hpp"

#include "Platform/x86/Helpers/FileSystemRegistry.hpp"
#include "Platform/x86/Helpers/TestFilesystem.hpp"
#include "ServicePool.hpp"
#include "Services/FileManagementService.hpp"

/**
 * Implementation of a filesystem using C++'s standard library for x86 file access.
 *
 * (Un)locking is implemented by setting the _write_ permission on a file. Reading or writing a file needs its _read_
 * permission. The root '/' of the paths is the working directory of the process.
 */
namespace Filesystem {
	namespace fs = std::filesystem;

	/**
	 * Returns the host path of a path of this file system, relative to the working directory of the process
	 */
	fs::path toHostPath(const etl::istring& path) {
		const fs::path relativePath = fs::path(path.data()).relative_path();
		return relativePath.empty() ? fs::path(".") : relativePath;
	}

	/**
	 * The number of bytes that runFileCopyTask() copies between two progress updates
	 */
	constexpr size_t ChunkSize = 1024;

	/**
	 * The IDs of the copy and move operations that runFileCopyTask() has yet to run.
	 */
	std::queue<FileCopyOperationId> queuedOperations;

	etl::optional<Error> createFile(const Path& path) {
		if (getNodeType(path)) {
			return Error::FileAlreadyExists;
		}

		std::ofstream file(toHostPath(path));

		file.flush();
		file.close();

		return etl::nullopt;
	}

	etl::optional<Error> deleteFile(const Path& path) {
		etl::optional<NodeType> nodeType = getNodeType(path);
		if (not nodeType) {
			return Error::FileDoesNotExist;
		}

		if (nodeType.value() != NodeType::File) {
			return Error::PathLeadsToDirectory;
		}

		if (getFileLockStatus(path) == FileLockStatus::Locked) {
			return Error::FileIsLocked;
		}

		bool successfulFileDeletion = fs::remove(toHostPath(path));

		if (successfulFileDeletion) {
			return etl::nullopt;
		} else {
			return Error::UnknownError;
		}
	}

	etl::optional<NodeType> getNodeType(const Path& path) {
		switch (fs::status(toHostPath(path)).type()) {
			case fs::file_type::regular:
				return NodeType::File;
			case fs::file_type::directory:
				return NodeType::Directory;
			default:
				return etl::nullopt;
		}
	}

	FileLockStatus getFileLockStatus(const Path& path) {
		fs::perms permissions = fs::status(toHostPath(path)).permissions();

		if ((permissions & fs::perms::owner_write) == fs::perms::none) {
			return FileLockStatus::Locked;
		}

		return FileLockStatus::Unlocked;
	}

	etl::expected<void, Error> lockFile(const Path& path) {
		etl::optional<NodeType> nodeType = getNodeType(path);
		if (not nodeType) {
			return etl::unexpected(Error::FileDoesNotExist);
		}

		if (nodeType.value() != NodeType::File) {
			return etl::unexpected(Error::PathLeadsToDirectory);
		}

		fs::perms permissions = fs::status(toHostPath(path)).permissions();

		auto newPermissions = permissions & ~fs::perms::owner_write;

		std::error_code ec;
		fs::permissions(toHostPath(path), newPermissions, ec);
		if (ec) {
			return etl::unexpected(Error::FilePermissionModificationFailed);
		}

		return {};
	}

	etl::expected<void, Error> unlockFile(const Path& path) {
		etl::optional<NodeType> nodeType = getNodeType(path);
		if (not nodeType) {
			return etl::unexpected(Error::FileDoesNotExist);
		}

		if (nodeType.value() != NodeType::File) {
			return etl::unexpected(Error::PathLeadsToDirectory);
		}

		fs::perms permissions = fs::status(toHostPath(path)).permissions();

		auto newPermissions = permissions | fs::perms::owner_write;

		std::error_code ec;
		fs::permissions(toHostPath(path), newPermissions, ec);
		if (ec) {
			return etl::unexpected(Error::FilePermissionModificationFailed);
		}

		return {};
	}

	etl::optional<Error> findFiles(const Path& repositoryPath, const ObjectPath& searchPattern, FoundFiles& foundFiles) {
		try {
			if (not fs::is_directory(toHostPath(repositoryPath))) {
				return Error::DirectoryDoesNotExist;
			}

			for (const auto& entry : fs::directory_iterator(toHostPath(repositoryPath))) {
				if (not entry.is_regular_file()) {
					continue;
				}
				const std::string fileName = entry.path().filename().string();
				if (fileName.size() > ObjectPathSize) {
					return Error::UnknownError;
				}
				if (FilepathValidators::matchesSearchPattern(ObjectPath(fileName.c_str()), searchPattern)) {
					if (foundFiles.paths.full()) {
						foundFiles.isTruncated = true;
						break;
					}
					Path foundPath = repositoryPath;
					if (foundPath.back() != '/') {
						foundPath.append("/");
					}
					foundPath.append(fileName.c_str());
					foundFiles.paths.push_back(foundPath);
				}
			}
		} catch ([[maybe_unused]] const fs::filesystem_error& e) {
			return Error::UnknownError;
		}
		return {};
	}

	void startFileCopyOperation(const FileCopyOperationId operationId) {
		queuedOperations.push(operationId);
	}

	etl::expected<Attributes, Error> getFileAttributes(const Path& path) {
		Attributes attributes{};

		auto nodeType = getNodeType(path);
		if (not nodeType) {
			return etl::unexpected(Error::FileDoesNotExist);
		}

		if (nodeType.value() != NodeType::File) {
			return etl::unexpected(Error::PathLeadsToDirectory);
		}

		attributes.sizeInBytes = fs::file_size(toHostPath(path));
		attributes.isLocked = getFileLockStatus(path) == FileLockStatus::Locked;

		return attributes;
	}

	etl::optional<Error> createDirectory(const Path& path) {
		if (getNodeType(path)) {
			return Error::DirectoryAlreadyExists;
		}

		fs::create_directory(toHostPath(path));

		return etl::nullopt;
	}

	etl::optional<Error> deleteDirectory(const Path& path) {
		etl::optional<NodeType> nodeType = getNodeType(path);
		if (not nodeType) {
			return Error::DirectoryDoesNotExist;
		}

		if (not fs::is_empty(toHostPath(path))) {
			return Error::DirectoryIsNotEmpty;
		}

		bool successfulFileDeletion = fs::remove(toHostPath(path));

		if (successfulFileDeletion) {
			return etl::nullopt;
		} else {
			return Error::UnknownError;
		}
	}

	etl::expected<void, Error> readFile(const Path& path, FileOffset offset, etl::span<uint8_t> buffer) {
		const auto attributes = getFileAttributes(path);
		if (not attributes.has_value()) {
			return etl::unexpected(attributes.error());
		}

		if ((fs::status(toHostPath(path)).permissions() & fs::perms::owner_read) == fs::perms::none) {
			return etl::unexpected(Error::ReadFailure);
		}

		if (static_cast<uint64_t>(offset) + buffer.size() > attributes.value().sizeInBytes) {
			return etl::unexpected(Error::ReadFailure);
		}

		std::ifstream file(toHostPath(path), std::ios::binary);
		if (not file) {
			return etl::unexpected(Error::ReadFailure);
		}

		file.seekg(offset);
		file.read(reinterpret_cast<char*>(buffer.data()), static_cast<std::streamsize>(buffer.size())); // NOLINT(cppcoreguidelines-pro-type-reinterpret-cast)
		if (not file) {
			return etl::unexpected(Error::ReadFailure);
		}

		return {};
	}

	etl::expected<void, Error> writeFile(const Path& path, FileOffset offset, etl::span<const uint8_t> data) {
		const auto attributes = getFileAttributes(path);
		if (not attributes.has_value()) {
			return etl::unexpected(attributes.error());
		}

		if (attributes.value().isLocked) {
			return etl::unexpected(Error::FileIsLocked);
		}

		if ((fs::status(toHostPath(path)).permissions() & fs::perms::owner_read) == fs::perms::none) {
			return etl::unexpected(Error::WriteFailure);
		}

		if (offset > attributes.value().sizeInBytes) {
			return etl::unexpected(Error::WriteFailure);
		}

		std::fstream file(toHostPath(path), std::ios::binary | std::ios::in | std::ios::out);
		if (not file) {
			return etl::unexpected(Error::WriteFailure);
		}

		file.seekp(offset);
		file.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size())); // NOLINT(cppcoreguidelines-pro-type-reinterpret-cast)
		file.flush();
		if (not file) {
			return etl::unexpected(Error::WriteFailure);
		}

		return {};
	}

	etl::expected<void, Error> renameDirectory(const Path& oldPath, const Path& newPath) {
		if (const etl::optional<NodeType> nodeType = getNodeType(oldPath); not nodeType) {
			return etl::unexpected(Error::DirectoryDoesNotExist);
		}

		try {
			for (const auto& entry: fs::recursive_directory_iterator(toHostPath(oldPath))) {
				const std::string entryPath = "/" + entry.path().generic_string();
				if (entryPath.size() > FullPathSize) {
					return etl::unexpected(Error::UnknownError);
				}
				if (entry.is_regular_file() && FileLockStatus::Locked == getFileLockStatus(entryPath.c_str())) {
					return etl::unexpected(Error::DirectoryContainsLockedFile);
				}
			}
		} catch ([[maybe_unused]] const fs::filesystem_error& e) {
			return etl::unexpected(Error::UnknownError);
		}

		std::error_code ec;
		fs::rename(toHostPath(oldPath), toHostPath(newPath), ec);
		if (ec) {
			return etl::unexpected(Error::UnknownError);
		}

		return {};
	}

	etl::optional<Error> reportDirectorySummary(const Path& path, DirectoryContentSummary& summary) {
		if (not getNodeType(path)) {
			return Error::DirectoryDoesNotExist;
		}

		try {
			for (const auto& entry : fs::directory_iterator(toHostPath(path))) {
				if (summary.notifications.full()) {
					summary.isTruncated = true;
					break;
				}
				const std::string objectName = entry.path().filename().string();
				if (objectName.size() > ObjectPathSize) {
					return Error::UnknownError;
				}
				summary.notifications.push_back({(entry.is_directory() ? NodeType::Directory : NodeType::File), objectName.c_str()});
			}
		} catch ([[maybe_unused]] const fs::filesystem_error& e) {
			return Error::UnknownError;
		}

		return {};
	}

	uint32_t getUnallocatedMemory() {
		// Dummy value for use during testing
		return 42U;
	}

	bool copyOperationInvolvesLocalPath(const Path& source, const Path& destination) {
		auto isRemote = [](const FileSystemDescriptor* fileSystem) {
			return fileSystem != nullptr && fileSystem->kind != FileSystemKind::OnboardLocal;
		};

		return not (isRemote(findFileSystemForPath(source)) && isRemote(findFileSystemForPath(destination)));
	}

	/**
	 * Copies or moves a file in chunks of ChunkSize bytes, and reports the progress and the end of its operation
	 */
	void performChunkedCopy(FileCopyOperationId operationId, const fs::path& source, const fs::path& destination, bool isMove) {
		Services.fileManagement.setOperationState(operationId, FileManagementService::FileCopyOperation::State::IN_PROGRESS);
		std::error_code error;
		const bool destinationExists = fs::exists(destination, error);
		if (error) {
			Services.fileManagement.notifyOperationFailure(operationId, Error::WriteFailure);
			return;
		}
		if (destinationExists) {
			Services.fileManagement.notifyOperationFailure(operationId, Error::FileAlreadyExists);
			return;
		}
		const size_t fileSize = fs::file_size(source, error);
		if (error) {
			Services.fileManagement.notifyOperationFailure(operationId, Error::ReadFailure);
			return;
		}
		if (isMove && FileLockStatus::Locked == getFileLockStatus(source.c_str())) {
			Services.fileManagement.notifyOperationFailure(operationId, Error::FailedToDeleteMovedFile);
			return;
		}
		std::ifstream sourceStream(source, std::ios::binary);
		if (!sourceStream.is_open()) {
			Services.fileManagement.notifyOperationFailure(operationId, Error::ReadFailure);
			return;
		}
		std::ofstream destinationStream(destination, std::ios::binary);
		if (!destinationStream.is_open()) {
			Services.fileManagement.notifyOperationFailure(operationId, Error::WriteFailure);
			return;
		}
		char buffer[ChunkSize];
		size_t transferred = 0;
		while (sourceStream.read(buffer, ChunkSize) || sourceStream.gcount() > 0) {
			const std::streamsize bytesRead = sourceStream.gcount();
			destinationStream.write(buffer, bytesRead);
			if (!destinationStream) {
				sourceStream.close();
				destinationStream.close();
				fs::remove(destination, error);
				Services.fileManagement.notifyOperationFailure(operationId, Error::WriteFailure);
				return;
			}
			transferred += static_cast<size_t>(bytesRead);
			if (not Services.fileManagement.updateOperationProgress(operationId, transferred, fileSize)) {
				sourceStream.close();
				destinationStream.close();
				fs::remove(destination, error);
				return;
			}
		}
		sourceStream.close();
		destinationStream.close();
		if (isMove && not fs::remove(source, error)) {
			Services.fileManagement.notifyOperationFailure(operationId, Error::FailedToDeleteMovedFile);
			return;
		}
		Services.fileManagement.notifyOperationSuccess(operationId);
	}

	void runFileCopyTask() {
		for (auto remaining = queuedOperations.size(); remaining > 0; remaining--) {
			const FileCopyOperationId operationId = queuedOperations.front();
			queuedOperations.pop();
			const auto* operation = Services.fileManagement.findFileCopyOperation(operationId);
			if (operation == nullptr) {
				continue;
			}
			if (operation->state == FileManagementService::FileCopyOperation::State::ON_HOLD) {
				queuedOperations.push(operationId);
				continue;
			}
			try {
				performChunkedCopy(operationId, toHostPath(operation->sourcePath), toHostPath(operation->targetPath),
				                   operation->type == FileManagementService::FileCopyOperation::Type::MOVE);
			} catch (const std::exception&) {
				Services.fileManagement.notifyOperationFailure(operationId, Error::UnknownError);
			}
		}
	}

	void initializeFileSystems() {
		registerFileSystem(FileSystemDescriptor{Path("/st23"), FileSystemKind::OnboardLocal});
		registerFileSystem(FileSystemDescriptor{Path("/remote"), FileSystemKind::GroundRemote});
	}

} // namespace Filesystem
