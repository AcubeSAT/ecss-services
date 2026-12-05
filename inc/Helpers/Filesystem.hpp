#pragma once

#include "ECSS_Definitions.hpp"
#include "Helpers/TypeDefinitions.hpp"
#include "etl/String.hpp"
#include "etl/expected.h"
#include "etl/optional.h"
#include "etl/vector.h"

namespace Filesystem {
	constexpr size_t FullPathSize = ECSSMaxStringSize;
	using Path = String<FullPathSize>;

	/**
	 * ObjectPathSize is half the maximum size, minus one character for the '/' delimiter between the
	 * repository and file paths.
	 */
	constexpr size_t ObjectPathSize = (FullPathSize / 2) - 1;
	using ObjectPath = String<ObjectPathSize>;

	/**
	 * The available metadata for a file
	 */
	struct Attributes {
		size_t sizeInBytes;
		bool isLocked;
	};

	/**
	 * The type of a node in the file system
	 */
	enum class NodeType : uint8_t {
		Directory = 0,
		File = 1
	};

	/**
	 * Possible errors returned by the filesystem during file creation
	 */
	enum class FileCreationError : uint8_t {
		FileAlreadyExists = 0,
		UnknownError = 255
	};

	/**
	 * Possible errors returned by the filesystem during file deletion
	 */
	enum class FileDeletionError : uint8_t {
		FileDoesNotExist = 0,
		PathLeadsToDirectory = 1,
		FileIsLocked = 2,
		UnknownError = 255
	};

	/**
	 * Possible errors returned by the filesystem during file locking/unlocking
	 */
	enum class FilePermissionModificationError : uint8_t {
		FileDoesNotExist = 0,
		PathLeadsToDirectory = 1,
		FilePermissionModificationFailed = 2,
		UnknownError = 255
	};

	/**
	 * Possible errors returned by the filesystem during directory creation
	 */
	enum class DirectoryCreationError : uint8_t {
		DirectoryAlreadyExists = 0,
		UnknownError = 255
	};

	/**
	 * Possible errors returned by the filesystem during directory deletion
	 */
	enum class DirectoryDeletionError : uint8_t {
		DirectoryDoesNotExist = 0,
		DirectoryIsNotEmpty = 1,
		UnknownError = 255
	};

	/**
	 * Possible errors returned by the filesystem during copy operations
	 */
	enum class FileCopyError : uint8_t {
		DestinationFileAlreadyExists = 0,
		ReadFailure = 1,
		WriteFailure = 2,
		CommunicationFailure = 3,
		InsufficientSpace = 4,
		FailedToDeleteMovedFile = 5,
		UnknownError = 255
	};

	/**
	 * The current file lock status
	 */
	enum class FileLockStatus : uint8_t {
		Unlocked = 0,
		Locked = 1,
	};

	/**
	 * Possible errors returned by the filesystem during a file attribute check
	 */
	enum class FileAttributeError : uint8_t {
		PathLeadsToDirectory = 0,
		FileDoesNotExist = 1
	};

	/**
	 * Creates a file using platform specific filesystem functions
	 * @param path A String representing the path on the filesystem
	 * @return Optionally, a file creation error. If no errors occur, returns etl::nullopt
	 */
	etl::optional<FileCreationError> createFile(const Path& path);

	/**
	 * Deletes a file using platform specific filesystem functions
	 * @param path A String representing the path on the filesystem
	 * @return Optionally, a file deletion error. If no errors occur, returns etl::nullopt
	 */
	etl::optional<FileDeletionError> deleteFile(const Path& path);

	/**
	 * Creates a directory using platform specific filesystem functions
	 * @param path A String representing the path on the filesystem
	 * @return Optionally, a directory creation error. If no errors occur, returns etl::nullopt
	 */
	etl::optional<DirectoryCreationError> createDirectory(const Path& path);

	/**
	 * Deletes a directory using platform specific filesystem functions
	 * @param path A String representing the path on the filesystem
	 * @return Optionally, a directory deletion error. If no errors occur, returns etl::nullopt
	 */
	etl::optional<DirectoryDeletionError> deleteDirectory(const Path& path);

	/**
	 * Retrieves metadata for a file at the given filesystem path.
	 * @param path Path object representing the location of the file.
	 * @return etl::expected containing an Attributes struct on success, or a FileAttributeError describing the failure.
	 */
	etl::expected<Attributes, FileAttributeError> getFileAttributes(const Path& path);

	/**
	 * Gets the type of node in the filesystem
	 * @param path A String representing the path on the filesystem
	 * @return A NodeType value, or nothing if the file can't be accessed
	 */
	etl::optional<NodeType> getNodeType(const Path& path);

	/**
	 * An overloaded function providing support for getNodeType on repository objects.
	 * @param objectPath A String representing a path on the filesystem
	 * @return A NodeType value
	 */
	inline etl::optional<NodeType> getNodeType(const ObjectPath& objectPath) {
		const Path path = objectPath.data();
		return getNodeType(path);
	}

	/**
	 * Checks whether a path lies within a repository path, matching whole directory names. The repository path has
	 * no leading or trailing slashes. The root path is empty and covers every path.
	 * @param path A String representing a path on the filesystem
	 * @param repositoryPath A String representing the repository path
	 * @return true if the path lies within the repository path, false otherwise.
	 */
	inline bool isInRepository(const etl::istring& path, const etl::istring& repositoryPath) {
		const size_t end = repositoryPath.size();
		return repositoryPath.empty() || (path.size() > end && path.compare(0, end, repositoryPath) == 0 && path[end] == '/');
	}

	/**
	 * Locks a file using the filesystem functions.
	 * @param path A String representing the path on the filesystem
	 */
	etl::expected<void, FilePermissionModificationError> lockFile(const Path& path);

	/**
	 * Unlocks a file using the filesystem functions.
	 * @param path A String representing the path on the filesystem
	 */
	etl::expected<void, FilePermissionModificationError> unlockFile(const Path& path);

	/**
	 * Starts a file copy operation, which copies or moves a file as the operation's type says. The platform reports
	 * the progress with FileManagementService::updateOperationProgress() and the end with
	 * FileManagementService::notifyOperationSuccess() or FileManagementService::notifyOperationFailure(). It reads the
	 * paths and the type with FileManagementService::findFileCopyOperation(), pauses the operation while it is on hold,
	 * and stops when updateOperationProgress() returns false, because TC[23,18] or TC[23,21] aborted the operation.
	 * The service doesn't lock its operations and frees an aborted operation's identifier at once. A platform that
	 * transfers files in another task serialises these calls with the TC task, and stops an aborted transfer before
	 * the TC task handles another TC[23,14] or TC[23,15].
	 * @param operationId The file copy operation ID.
	 */
	void startFileCopyOperation(FileCopyOperationId operationId);

	/**
	 * Gets the current file lock status
	 * @param path A String representing the path on the filesystem
	 * @return The FileLockStatus value
	 */
	FileLockStatus getFileLockStatus(const Path& path);

	/**
	 * Get the Unallocated Memory
	 * @return The unallocated memory in bytes
	 */
	uint32_t getUnallocatedMemory();

	/**
	 * Checks if a file copy operation is allowed between the source full path and the destination full path.
	 * If both the source and the destination paths belong to a remote repository returns false, else true.
	 * @param source The source path passed in as a String.
	 * @param destination The destination path passed in as a String.
	 * @return true if the copy file operation is allowed, false otherwise.
	 */
	bool copyOperationInvolvesLocalPath(const Path& source, const Path& destination);

} // namespace Filesystem
