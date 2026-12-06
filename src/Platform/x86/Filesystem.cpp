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
 * permission.
 */
namespace Filesystem {
	namespace fs = std::filesystem;

	/**
	 * The number of bytes that runFileCopyTask() copies between two progress updates
	 */
	constexpr size_t ChunkSize = 1024;

	/**
	 * The IDs of the copy and move operations that runFileCopyTask() has yet to run.
	 */
	std::queue<FileCopyOperationId> queuedOperations;

	etl::optional<FileCreationError> createFile(const Path& path) {
		if (getNodeType(path)) {
			return FileCreationError::FileAlreadyExists;
		}

		std::ofstream file(path.data());

		file.flush();
		file.close();

		return etl::nullopt;
	}

	etl::optional<FileDeletionError> deleteFile(const Path& path) {
		etl::optional<NodeType> nodeType = getNodeType(path);
		if (not nodeType) {
			return FileDeletionError::FileDoesNotExist;
		}

		if (nodeType.value() != NodeType::File) {
			return FileDeletionError::PathLeadsToDirectory;
		}

		if (getFileLockStatus(path) == FileLockStatus::Locked) {
			return FileDeletionError::FileIsLocked;
		}

		bool successfulFileDeletion = fs::remove(path.data());

		if (successfulFileDeletion) {
			return etl::nullopt;
		} else {
			return FileDeletionError::UnknownError;
		}
	}

	etl::optional<NodeType> getNodeType(const Path& path) {
		switch (fs::status(path.data()).type()) {
			case fs::file_type::regular:
				return NodeType::File;
			case fs::file_type::directory:
				return NodeType::Directory;
			default:
				return etl::nullopt;
		}
	}

	FileLockStatus getFileLockStatus(const Path& path) {
		fs::perms permissions = fs::status(path.data()).permissions();

		if ((permissions & fs::perms::owner_write) == fs::perms::none) {
			return FileLockStatus::Locked;
		}

		return FileLockStatus::Unlocked;
	}

	etl::expected<void, FilePermissionModificationError> lockFile(const Path& path) {
		etl::optional<NodeType> nodeType = getNodeType(path);
		if (not nodeType) {
			return etl::unexpected(FilePermissionModificationError::FileDoesNotExist);
		}

		if (nodeType.value() != NodeType::File) {
			return etl::unexpected(FilePermissionModificationError::PathLeadsToDirectory);
		}

		fs::perms permissions = fs::status(path.data()).permissions();

		auto newPermissions = permissions & ~fs::perms::owner_write;

		std::error_code ec;
		fs::permissions(path.data(), newPermissions, ec);
		if (ec) {
			return etl::unexpected(FilePermissionModificationError::FilePermissionModificationFailed);
		}

		return {};
	}

	etl::expected<void, FilePermissionModificationError> unlockFile(const Path& path) {
		etl::optional<NodeType> nodeType = getNodeType(path);
		if (not nodeType) {
			return etl::unexpected(FilePermissionModificationError::FileDoesNotExist);
		}

		if (nodeType.value() != NodeType::File) {
			return etl::unexpected(FilePermissionModificationError::PathLeadsToDirectory);
		}

		fs::perms permissions = fs::status(path.data()).permissions();

		auto newPermissions = permissions | fs::perms::owner_write;

		std::error_code ec;
		fs::permissions(path.data(), newPermissions, ec);
		if (ec) {
			return etl::unexpected(FilePermissionModificationError::FilePermissionModificationFailed);
		}

		return {};
	}

	etl::optional<FileSearchError> findFiles(const Path& repositoryPath, const ObjectPath& searchPattern, FoundFiles& foundFiles) {
		try {
			if (not fs::is_directory(repositoryPath.data())) {
				return FileSearchError::DirectoryDoesNotExist;
			}

			for (const auto& entry : fs::directory_iterator(repositoryPath.data())) {
				if (not entry.is_regular_file()) {
					continue;
				}
				const std::string fileName = entry.path().filename().string();
				if (fileName.size() > ObjectPathSize) {
					return FileSearchError::UnknownError;
				}
				if (FilepathValidators::matchesSearchPattern(ObjectPath(fileName.c_str()), searchPattern)) {
					if (foundFiles.paths.full()) {
						foundFiles.isTruncated = true;
						break;
					}
					foundFiles.paths.emplace_back(entry.path().string().c_str());
				}
			}
		} catch ([[maybe_unused]] const fs::filesystem_error& e) {
			return FileSearchError::UnknownError;
		}
		return {};
	}

	void startFileCopyOperation(const FileCopyOperationId operationId) {
		queuedOperations.push(operationId);
	}

	etl::expected<Attributes, FileAttributeError> getFileAttributes(const Path& path) {
		Attributes attributes{};

		auto nodeType = getNodeType(path);
		if (not nodeType) {
			return etl::unexpected(FileAttributeError::FileDoesNotExist);
		}

		if (nodeType.value() != NodeType::File) {
			return etl::unexpected(FileAttributeError::PathLeadsToDirectory);
		}

		attributes.sizeInBytes = fs::file_size(path.data());
		attributes.isLocked = getFileLockStatus(path) == FileLockStatus::Locked;

		return attributes;
	}

	etl::optional<DirectoryCreationError> createDirectory(const Path& path) {
		if (getNodeType(path)) {
			return DirectoryCreationError::DirectoryAlreadyExists;
		}

		fs::create_directory(path.data());

		return etl::nullopt;
	}

	etl::optional<DirectoryDeletionError> deleteDirectory(const Path& path) {
		etl::optional<NodeType> nodeType = getNodeType(path);
		if (not nodeType) {
			return DirectoryDeletionError::DirectoryDoesNotExist;
		}

		if (not fs::is_empty(path.data())) {
			return DirectoryDeletionError::DirectoryIsNotEmpty;
		}

		bool successfulFileDeletion = fs::remove(path.data());

		if (successfulFileDeletion) {
			return etl::nullopt;
		} else {
			return DirectoryDeletionError::UnknownError;
		}
	}

	etl::expected<void, FileAccessError> readFile(const Path& path, FileOffset offset, etl::span<uint8_t> buffer) {
		const auto attributes = getFileAttributes(path);
		if (not attributes.has_value()) {
			return etl::unexpected(FileAccessError::FileDoesNotExist);
		}

		if ((fs::status(path.data()).permissions() & fs::perms::owner_read) == fs::perms::none) {
			return etl::unexpected(FileAccessError::AccessFailed);
		}

		if (static_cast<uint64_t>(offset) + buffer.size() > attributes.value().sizeInBytes) {
			return etl::unexpected(FileAccessError::InvalidOffset);
		}

		std::ifstream file(path.data(), std::ios::binary);
		if (not file) {
			return etl::unexpected(FileAccessError::AccessFailed);
		}

		file.seekg(offset);
		file.read(reinterpret_cast<char*>(buffer.data()), static_cast<std::streamsize>(buffer.size())); // NOLINT(cppcoreguidelines-pro-type-reinterpret-cast)
		if (not file) {
			return etl::unexpected(FileAccessError::AccessFailed);
		}

		return {};
	}

	etl::expected<void, FileAccessError> writeFile(const Path& path, FileOffset offset, etl::span<const uint8_t> data) {
		const auto attributes = getFileAttributes(path);
		if (not attributes.has_value()) {
			return etl::unexpected(FileAccessError::FileDoesNotExist);
		}

		if (attributes.value().isLocked) {
			return etl::unexpected(FileAccessError::FileIsLocked);
		}

		if ((fs::status(path.data()).permissions() & fs::perms::owner_read) == fs::perms::none) {
			return etl::unexpected(FileAccessError::AccessFailed);
		}

		if (offset > attributes.value().sizeInBytes) {
			return etl::unexpected(FileAccessError::InvalidOffset);
		}

		std::fstream file(path.data(), std::ios::binary | std::ios::in | std::ios::out);
		if (not file) {
			return etl::unexpected(FileAccessError::AccessFailed);
		}

		file.seekp(offset);
		file.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size())); // NOLINT(cppcoreguidelines-pro-type-reinterpret-cast)
		file.flush();
		if (not file) {
			return etl::unexpected(FileAccessError::AccessFailed);
		}

		return {};
	}

	etl::expected<void, DirectoryRenameError> renameDirectory(const Path& oldPath, const Path& newPath) {
		if (const etl::optional<NodeType> nodeType = getNodeType(oldPath); not nodeType) {
			return etl::unexpected(DirectoryRenameError::DirectoryDoesNotExist);
		}

		try {
			for (const auto& entry: fs::recursive_directory_iterator(oldPath.data())) {
				const std::string entryPath = entry.path().string();
				if (entryPath.size() > FullPathSize) {
					return etl::unexpected(DirectoryRenameError::UnknownError);
				}
				if (entry.is_regular_file() && FileLockStatus::Locked == getFileLockStatus(entryPath.c_str())) {
					return etl::unexpected(DirectoryRenameError::DirectoryContainsLockedFile);
				}
			}
		} catch ([[maybe_unused]] const fs::filesystem_error& e) {
			return etl::unexpected(DirectoryRenameError::UnknownError);
		}

		std::error_code ec;
		fs::rename(oldPath.data(), newPath.data(), ec);
		if (ec) {
			return etl::unexpected(DirectoryRenameError::UnknownError);
		}

		return {};
	}

	etl::optional<ReportDirectorySummaryError> reportDirectorySummary(const Path& path, DirectoryContentSummary& summary) {
		if (not getNodeType(path)) {
			return ReportDirectorySummaryError::DirectoryDoesNotExist;
		}

		try {
			for (const auto& entry : fs::directory_iterator(path.data())) {
				if (summary.notifications.full()) {
					summary.isTruncated = true;
					break;
				}
				const std::string objectName = entry.path().filename().string();
				if (objectName.size() > ObjectPathSize) {
					return ReportDirectorySummaryError::UnknownError;
				}
				summary.notifications.push_back({(entry.is_directory() ? NodeType::Directory : NodeType::File), objectName.c_str()});
			}
		} catch ([[maybe_unused]] const fs::filesystem_error& e) {
			return ReportDirectorySummaryError::UnknownError;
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
			Services.fileManagement.notifyOperationFailure(operationId, FileCopyError::WriteFailure);
			return;
		}
		if (destinationExists) {
			Services.fileManagement.notifyOperationFailure(operationId, FileCopyError::DestinationFileAlreadyExists);
			return;
		}
		const size_t fileSize = fs::file_size(source, error);
		if (error) {
			Services.fileManagement.notifyOperationFailure(operationId, FileCopyError::ReadFailure);
			return;
		}
		if (isMove && FileLockStatus::Locked == getFileLockStatus(source.c_str())) {
			Services.fileManagement.notifyOperationFailure(operationId, FileCopyError::FailedToDeleteMovedFile);
			return;
		}
		std::ifstream sourceStream(source, std::ios::binary);
		if (!sourceStream.is_open()) {
			Services.fileManagement.notifyOperationFailure(operationId, FileCopyError::ReadFailure);
			return;
		}
		std::ofstream destinationStream(destination, std::ios::binary);
		if (!destinationStream.is_open()) {
			Services.fileManagement.notifyOperationFailure(operationId, FileCopyError::WriteFailure);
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
				Services.fileManagement.notifyOperationFailure(operationId, FileCopyError::WriteFailure);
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
			Services.fileManagement.notifyOperationFailure(operationId, FileCopyError::FailedToDeleteMovedFile);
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
				performChunkedCopy(operationId, operation->sourcePath.data(), operation->targetPath.data(),
				                   operation->type == FileManagementService::FileCopyOperation::Type::MOVE);
			} catch (const std::exception&) {
				Services.fileManagement.notifyOperationFailure(operationId, FileCopyError::UnknownError);
			}
		}
	}

	void initializeFileSystems() {
		registerFileSystem(FileSystemDescriptor{Path("st23"), FileSystemKind::OnboardLocal});
		registerFileSystem(FileSystemDescriptor{Path("remote"), FileSystemKind::GroundRemote});
	}

} // namespace Filesystem
