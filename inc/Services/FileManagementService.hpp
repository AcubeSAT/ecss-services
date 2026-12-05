#ifndef ECSS_SERVICES_FILEMANAGEMENTSERVICE_HPP
#define ECSS_SERVICES_FILEMANAGEMENTSERVICE_HPP

#include "ErrorHandler.hpp"
#include "Helpers/Filesystem.hpp"
#include "Service.hpp"
#include "etl/string_utilities.h"

/**
 * Implementation of ST[23] file management service
 *
 * ECSS 6.23 & 8.23
 *
 * @ingroup Services
 *
 * The filesystem of the satellite will be structured, meaning files are stored in within directories. For more info
 * check DDJF_OBSW.
 * @note The wildcard character is set to be '*'.
 * @note The "null terminator" between two variables with dynamic length is '0'
 *
 * @ingroup services
 *
 */
class FileManagementService : public Service {
public:
	inline static constexpr uint8_t ServiceType = 23;

	/**
     * The wildcard character accepted by the service
     */
	inline static constexpr char Wildcard = '*';

	/**
	 * The maximum possible size of a file, in bytes.
	 */
	inline static constexpr size_t MaxPossibleFileSizeBytes = 4096;

	/**
	 * The maximum number of file copy and move operations that can be on-going at the same time. Each operation keeps
	 * a copy of its request, about 1 KB, to report the completion of its execution.
	 */
	inline static constexpr uint8_t MaxConcurrentFileCopyOperations = 3;

	/**
	 * The file copy status reporting interval, in milliseconds, until a TC[23,22] sets one.
	 */
	inline static constexpr uint16_t DefaultFileCopyReportingIntervalMs = 1000;

	/**
	 * The shortest file copy status reporting interval, in milliseconds, that a TC[23,22] can set.
	 */
	inline static constexpr uint16_t MinFileCopyReportingIntervalMs = 1000;

	/**
	 * The longest file copy status reporting interval, in milliseconds, that a TC[23,22] can set.
	 */
	inline static constexpr uint16_t MaxFileCopyReportingIntervalMs = 60000;

	/**
	 * Whether the periodic reporting of the file copy status is enabled at start-up.
	 */
	inline static constexpr bool InitialPeriodicReportingState = false;

	/**
	 * The operation identifier of a file copy operation slot that holds no operation. Lookups skip free slots, and a
	 * request can use this identifier too.
	 */
	inline static constexpr FileCopyOperationId InvalidOperationId = 0;

	enum MessageType : uint8_t {
		CreateFile = 1,
		DeleteFile = 2,
		ReportAttributes = 3,
		CreateAttributesReport = 4,
		LockFile = 5,
		UnlockFile = 6,
		FindFiles = 7,
		FoundFilesReport = 8,
		CreateDirectory = 9,
		DeleteDirectory = 10,
		RenameDirectory = 11,
		ReportSummaryDirectory = 12,
		SummaryDirectoryReport = 13,
		CopyFile = 14,
		MoveFile = 15,
		SuspendFileCopyOperation = 16,
		ResumeFileCopyOperation = 17,
		AbortFileCopyOperation = 18,
		SuspendFileCopyOperationInPath = 19,
		ResumeFileCopyOperationInPath = 20,
		AbortFileCopyOperationInPath = 21,
		EnablePeriodicReportingOfFileCopy = 22,
		FileCopyStatusReport = 23,
		DisablePeriodicReportingOfFileCopy = 24
	};

	FileManagementService() {
		serviceType = ServiceType;
	}

	/**
	 * A file copy or move operation that a TC[23,14] or TC[23,15] request started, from its registration to its
	 * completion.
	 */
	struct FileCopyOperation {

		/**
		 * PENDING and IN_PROGRESS have the operation status values of ECSS Table 8-27, which TM[23,23] reports. The
		 * table has no value for the on-hold status that ECSS 6.23.5.5.4c lists, so TM[23,23] reports ON_HOLD as 2.
		 */
		enum class State : uint8_t {
			PENDING = 0,
			IN_PROGRESS = 1,
			ON_HOLD = 2,
			IDLE = 3
		};

		/**
		 * Whether the operation copies or moves the file
		 */
		enum class Type : uint8_t {
			COPY = 0,
			MOVE = 1
		};

		/**
		 * Possible errors returned while an operation is registered
		 */
		enum class OperationRegistrationError : uint8_t {
			MAXIMUM_CONCURRENT_OPERATIONS_REACHED = 0,
			OPERATION_ID_ALREADY_EXISTS = 1,
			UNKNOWN_ERROR = 255
		};

		FileCopyOperationId operationId = InvalidOperationId;
		State state = State::IDLE;
		Type type = Type::COPY;
		Filesystem::Path sourcePath;
		Filesystem::Path targetPath;
		uint32_t bytesTransferred = 0;
		uint32_t totalBytes = 0;
		/**
		 * The request that started the operation, which the reports of its completion of execution refer to
		 */
		Message requestMessage;

		FileCopyOperation() : sourcePath(""), targetPath("") {}

		/**
		 * Initializes the FileCopyOperation, so it can be picked up by the file transfer handler layer.
		 */
		void initialize(const FileCopyOperationId id, const Filesystem::Path& srcPath,
			const Filesystem::Path& dstPath, const Type opType, const Message& message) {
			operationId = id;
			sourcePath = srcPath;
			targetPath = dstPath;
			type = opType;
			state = State::PENDING;
			bytesTransferred = 0;
			totalBytes = 0;
			requestMessage = message;
		}

		/**
		 * Used to clear everything regarding a FileCopyOperation, so it can be removed safely.
		 */
		void reset() {
			operationId = InvalidOperationId;
			state = State::IDLE;
			type = Type::COPY;
			sourcePath.clear();
			targetPath.clear();
			bytesTransferred = 0;
			totalBytes = 0;
		}

		/**
		 * Moves the operation to @p newState, if isValidStateTransition() allows it.
		 * @return true if the state changed, false otherwise.
		 */
		bool setState(const State newState) {
			if (isValidStateTransition(state, newState)) {
				state = newState;
				return true;
			}
			return false;
		}

		/**
		 * Returns the progress of the transfer, as a percentage of the file size
		 */
		[[nodiscard]] uint8_t getProgressPercentage() const {
			constexpr uint64_t FullProgress = 100;
			if (totalBytes == 0) {
				return 0;
			}
			const uint64_t percentage = (bytesTransferred * FullProgress) / totalBytes;
			return static_cast<uint8_t>((percentage > FullProgress) ? FullProgress : percentage);
		}

		/**
		 * Returns whether the operation is on-going: pending, in progress or on hold
		 */
		[[nodiscard]] bool isActive() const {
			return state != State::IDLE;
		}

		/**
		 * Checks whether the source or the target of the operation lies within a repository path. The repository path has
		 * no leading or trailing slashes. The root path is empty and covers every operation.
		 */
		[[nodiscard]] bool involvesRepositoryPath(const etl::istring& repositoryPath) const {
			return Filesystem::isInRepository(sourcePath, repositoryPath) ||
				Filesystem::isInRepository(targetPath, repositoryPath);
		}

		/**
		 * Returns whether an operation can move from the state @p from to the state @p to
		 */
		static bool isValidStateTransition(const State from, const State to) {
			switch (from) {
				case State::PENDING:
					return to == State::IN_PROGRESS || to == State::ON_HOLD;
				case State::IN_PROGRESS:
					return to == State::ON_HOLD;
				case State::ON_HOLD:
					return to == State::PENDING;
				default:
					return false;
			}
		}
	};

	/**
	 * @brief Find an existing file copy operation by its identifier.
	 *
	 * Performs a linear search over the internal array of file copy operations
	 * and returns a pointer to the matching entry if it exists.
	 *
	 * @param operationId Unique identifier of the file copy operation to search for.
	 * @return Pointer to the matching FileCopyOperation if found, or nullptr if no such operation is currently registered.
	 *
	 */
	FileCopyOperation* findFileCopyOperation(FileCopyOperationId operationId);

	/**
	 * @brief Register and initialize a new file copy operation.
	 *
	 * Initializes an idle slot of the internal file copy operation table with the provided operation identifier, source
	 * path, target path, operation type, and associated request message. If another operation uses the operation
	 * identifier, or if no slot is idle, the function returns an appropriate registration error.
	 *
	 * @param operationId Unique identifier to associate with the new file copy operation.
	 * @param sourcePath  Full path of the file to be copied or moved.
	 * @param targetPath  Full path of the copied or moved file.
	 * @param type        Type of copy operation (e.g. copy or move).
	 * @param message     Request message associated with this operation, used for later
	 *                    completion or error reporting.
	 *
	 * @return etl::expected<void, FileCopyOperation::OperationRegistrationError>
	 *         An engaged expected on successful registration, or an error indicating why
	 *         the operation could not be registered.
	 */
	etl::expected<void, FileCopyOperation::OperationRegistrationError> addFileCopyOperation(FileCopyOperationId operationId,
							 const Filesystem::Path& sourcePath,
							 const Filesystem::Path& targetPath,
							 FileCopyOperation::Type type,
							 const Message& message);

	/**
	 * @brief Change the state of an existing file copy operation.
	 *
	 * Finds the operation associated with the given identifier and updates its internal state to the provided value.
	 * If the operation cannot be found, or FileCopyOperation::isValidStateTransition() forbids the change, the state
	 * remains unchanged.
	 *
	 * @param operationId Identifier of the operation whose state is to be updated.
	 * @param newState    New state to assign to the file copy operation.
	 *
	 * @return true  If the operation was found and its state was updated.
	 * @return false If no operation with the given identifier exists, or the state can't change to @p newState.
	 */
	bool setOperationState(FileCopyOperationId operationId, FileCopyOperation::State newState);

	/**
	 * @brief Update progress information for a file copy operation.
	 *
	 * Updates the number of bytes transferred and the total number of bytes for the specified operation, which the
	 * TM[23,23] reports show as a percentage. A PENDING operation, such as a resumed one, moves to IN_PROGRESS. The
	 * operation ends only when the platform calls notifyOperationSuccess() or notifyOperationFailure().
	 *
	 * @param operationId      Identifier of the operation to update.
	 * @param bytesTransferred Current number of bytes that have been successfully copied.
	 * @param totalBytes       Total number of bytes to be copied.
	 *
	 * @return true  If the operation exists.
	 * @return false If no operation with the given identifier exists, for example because TC[23,18] aborted it.
	 */
	bool updateOperationProgress(FileCopyOperationId operationId, uint32_t bytesTransferred, uint32_t totalBytes);

	/**
	 * @brief Signal successful completion of a file copy operation.
	 *
	 * Triggers the execution completion verification for the original request message and removes the corresponding
	 * operation from the internal registry. Returns if the operation is not found.
	 *
	 * @param operationId Identifier of the successfully completed operation.
	 */
	void notifyOperationSuccess(FileCopyOperationId operationId);

	/**
	 * @brief Report a failed file copy operation with a specific error.
	 *
	 * Maps the low-level filesystem copy error to a higher-level execution completion error type, reports it via
	 * the error handler using the original request message, and finally removes the operation from the registry.
	 * Returns if the operation is not found.
	 *
	 * @param operationId Identifier of the failed file copy operation.
	 * @param errorType   Reason for the failure as reported by the filesystem layer.
	 */
	void notifyOperationFailure(FileCopyOperationId operationId, Filesystem::FileCopyError errorType);

	/**
     * TC[23,1] Create a file at the provided repository path, give it the provided file name and file size
     * Checks done prior to creating a file:
     * - The size of the file is below the maximum allowed file size
     * - The path is valid, meaning it leads to an existing repository
     * - The repository's path and file's name do not contain a wildcard
     * - The file does not already exist
     * - The object type at the repository path is nothing but a directory (LFS_TYPE_DIR)
     * - The object path size is less than ECSSMaxStringSize
     *
     * @note Apart from the above checks, the _maximum file size_ telecommand argument is currently ignored.
     */
	void createFile(Message& message);

	/**
     * TC[23,2] Delete the file at the provided repository path, with the provided file name
     * Checks done prior to deleting a file:
     * - The path is valid, meaning it leads to an existing file
     * - The repository's path and file's name do not contain a wildcard
     * - The object type at the repository path is nothing but a directory (LFS_TYPE_REG)
     * - The object path size is less than ECSSMaxStringSize
     */
	void deleteFile(Message& message);

	/**
     * TC[23,3] Report attributes of a file at the provided repository path and file name
     * Checks done prior to reporting a file:
     * - The path is valid, meaning it leads to an existing file
     * - The repository's path and file's name do not contain a wildcard
     * - The object type at the repository path is nothing but a directory (LFS_TYPE_REG)
     * - The object path size is less than ECSSMaxStringSize
     */
	void reportAttributes(Message& message);

	/**
	 * TM[23,4] Create a report with the attributes from a file at the provided object path.
	 *
	 * Builds and stores a telemetry packet that carries the attributes of the given file,
	 * including its repository path, file name, size in bytes, and lock status, for later
	 * transmission to ground.
	 */
	void fileAttributeReport(const Filesystem::ObjectPath& repositoryPath, const Filesystem::ObjectPath& fileName, const Filesystem::Attributes& attributes);

	/**
	 * TC[23,5] Lock a file at the provided repository path and file name.
	 * Checks done prior to locking a file:
	 * - The path is valid, meaning it leads to an existing file
	 * - The repository's path and file's name do not contain a wildcard
	 */
	void lockFile(Message& message);

	/**
	 * TC[23,6] Unlock a file at the provided repository path and file name.
	 * Checks done prior to unlocking a file:
	 * - The path is valid, meaning it leads to an existing file
	 * - The repository's path and file's name do not contain a wildcard
	 */
	void unlockFile(Message& message);

	/**
	 * TC[23,7] Find a file at the provided repository and directory path,
	 * that matches the provided search pattern.
	 * Checks done prior to finding a file:
	 * - The repository's path does not contain a wildcard
	 * - The repository's path leads to a directory
	 * - The search pattern is valid
	 * The search covers the files directly in the repository, as Filesystem::findFiles() declares.
	 * A search that finds more files than Filesystem::MaxFoundFiles, or more than one TM[23,8] of ECSSMaxMessageSize
	 * holds, is rejected. ECSS 5.4.11.3.2b rejects only responses longer than the largest CCSDS packet.
	 * @param message A TC[23,7] message containing the repository path and the search pattern
	 */
	void findFiles(Message& message);

	/**
	 * TM[23,8] Create a report containing the full paths of all files found by TC[23,7] find a file.
	 * @param repositoryPath The repository path of the TC[23,7] request, without leading or trailing slashes.
	 * @param searchPattern The search pattern of the TC[23,7] request.
	 * @param foundFiles Collection of absolute paths for every file that matched the search pattern.
	 */
	void foundFilesReport(const Filesystem::ObjectPath& repositoryPath, const Filesystem::ObjectPath& searchPattern, const Filesystem::FoundFiles& foundFiles);

	/**
	 * TC[23,9] Create a directory on the filesystem.
	 *
	 * Reads the repository path and directory path from the telecommand, concatenates them into a full directory path,
	 * and validates that:
	 * - No wildcard characters are present in the resulting object path.
	 * - The repository path exists and refers to a directory.
	 * If the checks pass, attempts to create the directory; if a directory with the same path already exists or another
	 * error occurs, an appropriate execution-completion error is reported.
	 */
	void createDirectory(Message& message);

	/**
	 * TC[23,10] Delete a directory from the filesystem.
	 *
	 * Reads the repository path and directory path from the telecommand, concatenates them into a full directory path,
	 * and validates that:
	 * - No wildcard characters are present in the resulting object path.
	 * - The repository path exists and refers to a directory.
	 * If the directory deletion fails because the directory does not exist, is not empty, or for another reason,
	 * an appropriate execution-completion error is reported.
	 */
	void deleteDirectory(Message& message);

	/**
	 * TC[23,11] Rename a directory
	 * Checks done prior to renaming a directory:
	 * - The repository's path and the directory names do not contain a wildcard
	 * - The repository's path leads to a directory
	 * - The old directory name is a valid object name that leads to a directory in the repository
	 * - The new directory name is a valid object name that no object in the repository has
	 */
	void renameDirectory(Message& message);

	/**
	 * TC[23,12] Summary-report the content of a repository/directory.
	 * Only reports direct children.
	 * A repository with more objects than Filesystem::MaxDirectoryNotifications, or more than one TM[23,13] of
	 * ECSSMaxMessageSize holds, is rejected. ECSS 5.4.11.3.2b rejects only responses longer than the largest CCSDS
	 * packet.
	 */
	void reportSummaryDirectory(Message& message);

	/**
	 * TM[23,13] Create a report with the content of a repository/directory.
	 * @param repositoryPath The repository path of the TC[23,12] request, without leading or trailing slashes.
	 * @param summary The objects that the filesystem found in the repository.
	 */
	void summaryDirectoryReport(const Filesystem::ObjectPath& repositoryPath, const Filesystem::DirectoryContentSummary& summary);

	/**
	 * TC[23,14] Copy a file in the requested path.
	 *
	 * Parses a file-copy request from the telecommand, including operation identifier, source path and target path,
	 * and validates that the copy operation can be registered and started.
	 * If validation succeeds, registers the file copy operation and instructs the filesystem to start copying the file
	 * associated with the given operation ID; on validation failure, a suitable error is reported.
	 */
	void copyFile(Message& message);

	/**
	 * TC[23,15] Move a file to the requested path.
	 *
	 * Parses a file-move request from the telecommand, including operation identifier, source path and target path,
	 * and validates that the move operation can be registered and started.
	 * If validation succeeds, registers the file move operation and instructs the filesystem to start moving the file
	 * associated with the given operation ID; on validation failure, a suitable error is reported.
	 */
	void moveFile(Message& message);

	/**
	 * TC[23,16] Suspend file copy operations.
	 *
	 * Reads a list of file copy operation identifiers from the telecommand and, for each one that exists, attempts to
	 * transition the operation state from PENDING or IN_PROGRESS to ON_HOLD.
	 * If an operation ID cannot be found, an execution-start error is reported for that ID, while processing of the
	 * remaining IDs continues.
	 */
	void suspendFileCopyOperations(Message& message);

	/**
	 * TC[23,17] Resume file copy operations.
	 *
	 * Reads a list of file copy operation identifiers from the telecommand and, for each one that exists, attempts to
	 * transition the operation state from ON_HOLD back to PENDING, until the file transfer handler continues it.
	 * If an operation ID cannot be found, an execution-start error is reported for that ID, while processing of the
	 * remaining IDs continues.
	 */
	void resumeFileCopyOperations(Message& message);

	/**
	 * TC[23,18] Abort file copy operations.
	 *
	 * Reads a list of file copy operation identifiers from the telecommand and removes each operation among them from
	 * the internal registry. Each aborted operation gets a failed completion of execution report for its copy or move
	 * request.
	 * If an operation ID is not found, an execution-start error is reported for that ID, while processing of the
	 * remaining IDs continues.
	 */
	void abortFileCopyOperations(Message& message);

	/**
	 * TC[23,19] Suspend all file copy operations involving a repository path.
	 *
	 * Reads a repository path from the telecommand and scans all registered file copy operations, transitioning any
	 * operation that is PENDING or IN_PROGRESS and involves this repository path into the ON_HOLD state.
	 */
	void suspendFileCopyOperationsInPath(Message& message);

	/**
	 * TC[23,20] Resume all file copy operations involving a repository path.
	 *
	 * Reads a repository path from the telecommand and scans all registered file copy operations, transitioning any
	 * operation that is ON_HOLD and involves this repository path back into the PENDING state.
	 * ECSS 6.23.5.3.4d leaves out the repository path condition, which the request's title and 6.23.5.3.4c imply.
	 */
	void resumeFileCopyOperationsInPath(Message& message);

	/**
	 * TC[23,21] Abort all file copy operations involving a repository path.
	 *
	 * Reads a repository path from the telecommand and, for each on-going operation involving the repository path,
	 * reports a failed completion of execution for its copy or move request and removes the operation from the
	 * internal registry.
	 * If no file copy operations are on-going, an execution-start error is reported, as ECSS 6.23.5.4.2d requires.
	 * ECSS 6.23.5.4.2f leaves out the repository path condition, which the request's title and 6.23.5.4.2c imply.
	 */
	void abortFileCopyOperationsInPath(Message& message);

	/**
	 * TC[23,22] Enable the periodic reporting of the file copy status.
	 *
	 * Reads the requested reporting interval from the telecommand and verifies that it lies within the allowed bounds.
	 * If the interval is valid, stores it and enables periodic generation of file copy status reports.
	 * If the interval is out of range, an execution-start error is reported and the periodic reporting is left as it is.
	 * The interval is a uint16 in milliseconds, like the reporting interval of TC[4,4], instead of the relative time of
	 * ECSS Figure 8-282.
	 */
	void enablePeriodicFileCopyStatusReporting(Message& message);

	/**
	 * TM[23,23] File copy status report.
	 *
	 * Generates and queues a telemetry packet summarizing the current status of active file copy operations, to be sent
	 * periodically or on demand depending on the configured reporting policy.
	 * Each notification includes the progress of its operation as a percentage of the file size, the optional progress
	 * indicator of ECSS 6.23.5.5.1a.
	 * The platform calls it every getFileCopyReportingIntervalMs() while getPeriodicFileCopyReportingStatus() is true.
	 */
	void generateFileCopyStatusReport();

	/**
	 * Returns whether TC[23,22] enabled the periodic reporting of the file copy status, an observable of ECSS 6.23.5.6a.
	 */
	bool getPeriodicFileCopyReportingStatus() const {
		return periodicFileCopyReportingEnabled;
	}

	/**
	 * Returns whether at least one file copy operation is in progress, an observable of ECSS 6.23.5.6a.
	 */
	bool isFileCopyOperationInProgress() const {
		return hasFileCopyOperationInState(FileCopyOperation::State::IN_PROGRESS);
	}

	/**
	 * Returns whether at least one file copy operation is on hold, an observable of ECSS 6.23.5.6a.
	 */
	bool isFileCopyOperationOnHold() const {
		return hasFileCopyOperationInState(FileCopyOperation::State::ON_HOLD);
	}

	/**
	 * Returns the interval of the periodic file copy status reports, in milliseconds.
	 */
	uint16_t getFileCopyReportingIntervalMs() const {
		return fileCopyReportingIntervalMs;
	}

	/**
	 * TC[23,24] Disable the periodic reporting of the file copy status.
	 *
	 * Validates the telecommand type and, if accepted, disables the generation of periodic file copy status reports
	 * while leaving any ongoing copy operations unaffected.
	 */
	void disablePeriodicFileCopyStatusReporting(const Message& message);

	/**
	 * Ask the FS for the available unallocated memory and return it.
	 *
	 * @return uint32_t The bytes of available unallocated memory
	 */
	uint32_t getUnallocatedMemory();

	/**
	 * It is responsible to call the suitable function that executes a tele-command packet. The source of that packet
	 * is the ground station.
	 *
	 * @note This function is called from the main execute() that is defined in the file MessageParser.hpp
	 * @param message Contains the necessary parameters to call the suitable subservice
	 */
	void execute(Message& message);

private:
	using ObjectPath = Filesystem::ObjectPath;
	using Path = Filesystem::Path;

	/**
	 * Returns the full filesystem path for an object given the repository path and the file path
	 * @param repositoryPath The repository path
	 * @param filePath The file path
	 * @return The full path, where the repository path and file path are separated by a single '/' (slash)
	 *
	 * @note All leading and trailing slashes are removed from the repositoryPath and filePath objects.
	 */
	inline static Path getFullPath(ObjectPath& repositoryPath, ObjectPath& filePath) {
		etl::trim_from_left(repositoryPath, "/");
		etl::trim_from_right(repositoryPath, "/");

		etl::trim_from_left(filePath, "/");
		etl::trim_from_right(filePath, "/");

		Path fullPath = ("");
		fullPath.append(repositoryPath);
		fullPath.append("/");
		fullPath.append(filePath);
		return fullPath;
	}

	/**
	 * Returns the trimmed filesystem path for a repository.
	 * @param repositoryPath The repository path; leading and trailing slashes are removed in-place.
	 * @return The trimmed repository path as a full Path string.
	 */
	static Path getRepositoryPath(ObjectPath& repositoryPath) {
		trim_from_left(repositoryPath, "/");
		trim_from_right(repositoryPath, "/");
		Path path = ("");
		path.append(repositoryPath);
		return path;
	}

	/**
	 * The operation identifier and the full source and target paths of a TC[23,14] or TC[23,15] request
	 */
	struct FileCopyRequest {
		FileCopyOperationId operationId = 0;
		Filesystem::Path sourceFullPath = "";
		Filesystem::Path targetFullPath = "";
	};

	/**
	 * @brief Validate and register a new file copy operation.
	 *
	 * Performs a series of checks on the requested file copy operation before registering it in the internal operation table.
	 * The function verifies that:
	 * - The source and target paths do not contain wildcard characters.
	 * - The source path refers to an existing regular file (not a directory). A platform with remote file systems
	 *   answers Filesystem::getNodeType() for their paths too, or it can't copy from them.
	 * - At least one of the paths involves the local repository.
	 * - For a move, the source file is not locked.
	 *
	 * If any of these checks fail, an appropriate execution-start error is reported using the provided @p message and
	 * the function returns false. If all checks pass, it attempts to register the operation via addFileCopyOperation(),
	 * which rejects an operation identifier that another operation uses, or a full operation table; any registration
	 * error is translated to a corresponding execution-start error and also causes the function to return false.
	 *
	 * @param message        Telecommand message used for error reporting.
	 * @param operationId    Identifier requested for the new file copy operation.
	 * @param sourceFullPath Fully qualified source path of the file to be copied.
	 * @param targetFullPath Fully qualified target path where the file will be copied.
	 * @param operationType  Type of copy operation being requested.
	 *
	 * @return true  If all validation checks pass and the operation is successfully registered.
	 * @return false If validation fails or the operation cannot be registered.
	 */
	bool validateFileCopyOperationRegistration(
		const Message& message,
		FileCopyOperationId operationId,
		const Filesystem::Path& sourceFullPath,
		const Filesystem::Path& targetFullPath,
		FileCopyOperation::Type operationType);

	/**
	 * Reads a TC[23,14] or TC[23,15] request.
	 */
	static FileCopyRequest parseFileCopyRequest(Message& message);

	/**
	 * Reports a failed completion of execution with @p error for the request of @p operation, and frees its slot.
	 */
	static void failFileCopyOperation(FileCopyOperation& operation, ErrorHandler::ExecutionCompletionErrorType error);

	/**
	 * Returns whether at least one file copy operation is in @p state
	 */
	bool hasFileCopyOperationInState(FileCopyOperation::State state) const;

	/**
	 * The slots of the file copy operations. A slot in the IDLE state holds no operation.
	 */
	std::array<FileCopyOperation, MaxConcurrentFileCopyOperations> fileCopyOperations{};

	/**
	 * Whether TC[23,22] enabled the periodic reporting of the file copy status
	 */
	bool periodicFileCopyReportingEnabled = InitialPeriodicReportingState;

	/**
	 * The file copy status reporting interval, in milliseconds
	 */
	uint16_t fileCopyReportingIntervalMs = DefaultFileCopyReportingIntervalMs;
};

#endif //ECSS_SERVICES_FILEMANAGEMENTSERVICE_HPP
