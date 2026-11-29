#include "Helpers/Filesystem.hpp"
#include <filesystem>
#include <fstream>
#include <queue>
#include <system_error>

#include "Helpers/FileSystemRegistry.hpp"
#include "Helpers/FilepathValidators.hpp"
#include "ServicePool.hpp"
#include "Services/FileManagementService.hpp"

/**
 * Implementation of a filesystem using C++'s standard library for x86 file access.
 *
 * (Un)locking is implemented by setting the _write_ permission on a file.
 */
namespace Filesystem {
	namespace fs = std::filesystem;

	static constexpr size_t ChunkSize = 1024;

	/**
	 * The IDs of the copy and move operations that runFileCopyTask() has yet to run.
	 */
	static std::queue<uint16_t> queuedOperations;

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

	void copyFile(const uint16_t operationId) {
		queuedOperations.push(operationId);
	}

	void moveFile(const uint16_t operationId) {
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

	uint32_t getUnallocatedMemory() {
		// Dummy value for use during testing
		return 42U;
	}

	bool copyOperationInvolvesLocalPath(const Path& source, const Path& destination) {
		const auto srcFs = findFileSystemForPath(source);
		const auto dstFs = findFileSystemForPath(destination);

		auto isLocal = [](const etl::optional<FileSystemDescriptor>& fs) {
			return fs.has_value() && fs->kind == FileSystemKind::OnboardLocal;
		};

		return isLocal(srcFs) || isLocal(dstFs);
	}

	template<bool IsMove>
	void performChunkedCopy(uint16_t operationId, const fs::path& source, const fs::path& destination) {
		Services.fileManagement.setOperationState(operationId, FileManagementService::FileCopyOperation::State::IN_PROGRESS);
		if (fs::exists(destination)) {
			Services.fileManagement.setOperationState(operationId,FileManagementService::FileCopyOperation::State::FAILED);
			Services.fileManagement.notifyOperationFailure(operationId,FileCopyError::DestinationFileAlreadyExists);
			return;
		}
	    std::ifstream sourceStream(source, std::ios::binary);
	    if (!sourceStream.is_open()) {
    		Services.fileManagement.setOperationState(operationId, FileManagementService::FileCopyOperation::State::FAILED);
	        Services.fileManagement.notifyOperationFailure(operationId, FileCopyError::ReadFailure);
	        return;
	    }
	    std::ofstream destinationStream(destination, std::ios::binary);
	    if (!destinationStream.is_open()) {
    		Services.fileManagement.setOperationState(operationId, FileManagementService::FileCopyOperation::State::FAILED);
	        Services.fileManagement.notifyOperationFailure(operationId, FileCopyError::WriteFailure);
	        return;
	    }
	    size_t fileSize = fs::file_size(source);
	    char buffer[ChunkSize];
	    size_t transferred = 0;
	    while (sourceStream.read(buffer, ChunkSize) || sourceStream.gcount() > 0) {
	        std::streamsize bytesRead = sourceStream.gcount();
	        destinationStream.write(buffer, bytesRead);
	        if (!destinationStream) {
	            sourceStream.close();
	            destinationStream.close();
	            fs::remove(destination);
        		Services.fileManagement.setOperationState(operationId, FileManagementService::FileCopyOperation::State::FAILED);
	            Services.fileManagement.notifyOperationFailure(operationId, FileCopyError::WriteFailure);
	            return;
	        }
	        transferred += static_cast<size_t>(bytesRead);
			if (auto result = Services.fileManagement.updateOperationProgress(operationId, transferred, fileSize);
				!result.has_value()) {
				Services.fileManagement.setOperationState(operationId, FileManagementService::FileCopyOperation::State::FAILED);
				switch (result.error()) {
					case FileManagementService::FileCopyOperation::OperationProgressUpdateError::FILE_COPY_OPERATION_NOT_FOUND:
						Services.fileManagement.notifyOperationFailure(operationId, FileCopyError::FileCopyOperationNotFound);
						break;
					case FileManagementService::FileCopyOperation::OperationProgressUpdateError::INVALID_OPERATION_STATE_TRANSITION:
					default:
						Services.fileManagement.notifyOperationFailure(operationId, FileCopyError::FailedToUpdateOperationState);
						break;
				}
				return;
			}
	    }
		if constexpr (IsMove) {
			if (!fs::remove(source)) {
				Services.fileManagement.setOperationState(operationId, FileManagementService::FileCopyOperation::State::FAILED);
				Services.fileManagement.notifyOperationFailure(operationId, FileCopyError::FailedToDeleteMovedFile);
				return;
			}
		}
		sourceStream.close();
	    destinationStream.close();
	    Services.fileManagement.notifyOperationSuccess(operationId);
	}

	void runFileCopyTask() {
		for (auto remaining = queuedOperations.size(); remaining > 0; remaining--) {
			const uint16_t operationId = queuedOperations.front();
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
				if (operation->type == FileManagementService::FileCopyOperation::Type::COPY) {
					performChunkedCopy<false>(operationId, operation->sourcePath.data(), operation->targetPath.data());
				} else {
					performChunkedCopy<true>(operationId, operation->sourcePath.data(), operation->targetPath.data());
				}
			} catch (const std::exception&) {
				Services.fileManagement.setOperationState(operationId, FileManagementService::FileCopyOperation::State::FAILED);
				Services.fileManagement.notifyOperationFailure(operationId, FileCopyError::UnknownError);
			}
		}
	}

	etl::expected<void, FileSystemInitializationError> initializeFileSystems() {
		using Filesystem::FileSystemDescriptor;
		using Filesystem::FileSystemRole;
		using Filesystem::FileSystemKind;

		if (!registerFileSystem(FileSystemDescriptor{
			.prefix = Path("st23"),
			.role   = FileSystemRole::SourceAndDestination,
			.kind   = FileSystemKind::OnboardLocal})) {
			return etl::unexpected(FileSystemInitializationError::FileSystemListIsFull);
		}

		if (!registerFileSystem(FileSystemDescriptor{
			.prefix = Path("remote"),
			.role   = FileSystemRole::SourceAndDestination,
			.kind   = FileSystemKind::GroundRemote})) {
			return etl::unexpected(FileSystemInitializationError::FileSystemListIsFull);
		}

		return{};
	}

} // namespace Filesystem
