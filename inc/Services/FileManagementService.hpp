#ifndef ECSS_SERVICES_FILEMANAGEMENTSERVICE_HPP
#define ECSS_SERVICES_FILEMANAGEMENTSERVICE_HPP

#include "ErrorHandler.hpp"
#include "Helpers/Filesystem.hpp"
#include "Service.hpp"

/**
 * Implementation of the ST[23] file management service (ECSS 6.23 and 8.23).
 *
 * Each path in a request is a length-prefixed octet string. A repository path of length zero selects the
 * root directory. In TC[23,19-21], the root matches every active file copy.
 *
 * Even a request for the root must include the length field. If the service cannot read the length or
 * the full path, it rejects the request before performing any operation (6.1.4.3f). With request
 * verification enabled, ST[01] reports this failure in TM[1,2].
 *
 * @ingroup Services
 */
class FileManagementService : public Service {
public:
	inline static constexpr uint8_t ServiceType = 23;

	/**
	 * TC[23,1-15] allow this wildcard only in the search pattern of TC[23,7].
	 */
	inline static constexpr char Wildcard = '*';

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
		 * Initializes a pending copy or move. Collapsing repeated slashes in both paths lets TC[23,19-21]
		 * match the operation by repository even when the caller registered it directly.
		 */
		void initialize(const FileCopyOperationId id, const Filesystem::Path& srcPath,
			const Filesystem::Path& dstPath, const Type opType, const Message& message) {
			operationId = id;
			sourcePath = srcPath;
			targetPath = dstPath;
			collapseRepeatedSlashes(sourcePath);
			collapseRepeatedSlashes(targetPath);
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
		 * Checks whether the source or the target of the operation lies within a repository path, as
		 * Filesystem::isInRepository() matches them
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
	void notifyOperationFailure(FileCopyOperationId operationId, Filesystem::Error errorType);

	/**
	 * TC[23,1] Create an empty file in an existing directory. The file name must be unused in that directory.
	 *
	 * @note The maximum size field must be zero because this filesystem supports only unbounded files (8.23.2.1c).
	 */
	void createFile(Message& message);

	/**
	 * TC[23,2] Delete an unlocked file from the specified directory.
	 */
	void deleteFile(Message& message);

	/**
	 * TC[23,3] Request the size and lock status of an existing file in a TM[23,4] report.
	 */
	void reportAttributes(Message& message);

	/**
	 * TM[23,4] Report the size and lock status of the file specified in TC[23,3].
	 * @param repositoryPath The normalized path of the repository containing the file.
	 * @param fileName The normalized name of the file within that repository.
	 * @param attributes The file attributes returned by the filesystem.
	 */
	void fileAttributeReport(const Filesystem::ObjectPath& repositoryPath, const Filesystem::ObjectPath& fileName,
	                         const Filesystem::Attributes& attributes);

	/**
	 * TC[23,5] Lock an existing file to prevent changes to its contents.
	 */
	void lockFile(Message& message);

	/**
	 * TC[23,6] Unlock a file to allow changes to its contents.
	 */
	void unlockFile(Message& message);

	/**
	 * TC[23,7] Find matching files directly inside the specified directory.
	 * The pattern applies only to file names. It must contain at least one character and no slashes.
	 *
	 * All matches must fit in one TM[23,8] report. The service rejects the request if it finds more than
	 * Filesystem::MaxFoundFiles matches or if the report size reaches ECSSMaxMessageSize.
	 * This size limit is stricter than the CCSDS packet size limit in ECSS 5.4.11.3.2b.
	 * @param message The request containing the repository path and the search pattern.
	 */
	void findFiles(Message& message);

	/**
	 * TM[23,8] Report the absolute paths of the files found by TC[23,7].
	 * @param repositoryPath The normalized path of the repository searched.
	 * @param searchPattern The original search pattern from the request.
	 * @param foundFiles The matching files returned by Filesystem::findFiles().
	 */
	void foundFilesReport(const Filesystem::ObjectPath& repositoryPath, const Filesystem::ObjectPath& searchPattern,
	                      const Filesystem::FoundFiles& foundFiles);

	/**
	 * TC[23,9] Create a subdirectory in an existing directory. The new name must be unused in that directory.
	 */
	void createDirectory(Message& message);

	/**
	 * TC[23,10] Delete an empty directory from the specified repository.
	 */
	void deleteDirectory(Message& message);

	/**
	 * TC[23,11] Rename a directory within the same repository. Both names must be valid object names.
	 * The new name must be unused in that repository.
	 *
	 * The service rejects the rename if the directory or any of its subdirectories contains a locked file.
	 */
	void renameDirectory(Message& message);

	/**
	 * TC[23,12] Request a summary of the files and directories directly inside a repository.
	 * The entire summary must fit in one TM[23,13] report. The service rejects the request if the summary
	 * exceeds Filesystem::MaxDirectoryNotifications entries or if the report size reaches ECSSMaxMessageSize.
	 * As in TC[23,7], this size limit is stricter than the one in ECSS 5.4.11.3.2b.
	 */
	void reportSummaryDirectory(Message& message);

	/**
	 * TM[23,13] List the files and directories directly inside the repository specified in TC[23,12].
	 * @param repositoryPath The normalized path of the repository.
	 * @param summary The name and type of each object in that repository.
	 */
	void summaryDirectoryReport(const Filesystem::ObjectPath& repositoryPath,
	                            const Filesystem::DirectoryContentSummary& summary);

	/**
	 * TC[23,14] Copy a file to the target path. The filesystem starts the copy only if the service
	 * registers the operation under the requested identifier.
	 */
	void copyFile(Message& message);

	/**
	 * TC[23,15] Move an unlocked file to the target path. The service registers the move in the same
	 * way as a copy (TC[23,14]).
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
	 * TC[23,19] Suspend copies whose source or target lies in the specified repository.
	 * Each matching operation in PENDING or IN_PROGRESS moves to ON_HOLD.
	 */
	void suspendFileCopyOperationsInPath(Message& message);

	/**
	 * TC[23,20] Resume suspended copies whose source or target lies in the specified repository.
	 * Each matching operation moves from ON_HOLD to PENDING.
	 *
	 * @note The repository condition follows the request title and ECSS 6.23.5.3.4c.
	 * ECSS 6.23.5.3.4d omits this condition.
	 */
	void resumeFileCopyOperationsInPath(Message& message);

	/**
	 * TC[23,21] Abort active copies whose source or target lies in the specified repository.
	 * For each match, the service reports a failed completion of the original copy or move request
	 * before removing the operation from the registry.
	 *
	 * The service reports a failed start of execution only if there are no active copies in any
	 * repository (ECSS 6.23.5.4.2d). If copies are active only in other repositories, the request succeeds
	 * without aborting any of them.
	 *
	 * @note The repository condition follows the request title and ECSS 6.23.5.4.2c.
	 * ECSS 6.23.5.4.2f omits this condition.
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
	 * Collapses consecutive slashes in @p path without removing the leading slash of an absolute path.
	 */
	static void collapseRepeatedSlashes(etl::istring& path);

	/**
	 * Converts the next path field in @p message to the form used in reports.
	 * For example, "/logs//today/" becomes "logs/today".
	 * @param message The request positioned at the length of the path field.
	 * @param path The path without leading or trailing slashes and with one slash between components.
	 * @return true if the entire field was read, even if its length was zero.
	 * @return false if the field is incomplete or too long for @p path.
	 */
	[[nodiscard]] static bool readAndNormalizePath(Message& message, ObjectPath& path);

	/**
	 * Reads the repository path followed by the name of the file or directory within it.
	 * @param message The request positioned at the repository path field.
	 * @param repositoryPath The normalized repository path.
	 * @param objectName The normalized file or directory name.
	 * @return true if both fields were read, false otherwise.
	 */
	[[nodiscard]] static bool readObjectPath(Message& message, ObjectPath& repositoryPath, ObjectPath& objectName) {
		return readAndNormalizePath(message, repositoryPath) && readAndNormalizePath(message, objectName);
	}

	/**
	 * Converts a repository path from a request to an absolute filesystem path.
	 * @param repositoryPath The normalized repository path.
	 * @return The path prefixed with a slash, or "/" if @p repositoryPath is empty.
	 */
	static Path getRepositoryPath(const ObjectPath& repositoryPath) {
		Path path("/");
		path.append(repositoryPath);
		return path;
	}

	/**
	 * Combines the two path fields of a request into an absolute filesystem path.
	 * @param repositoryPath The normalized repository path.
	 * @param objectName The normalized file or directory name.
	 * @return The path to @p objectName within @p repositoryPath, with a single slash between components.
	 */
	static Path getFullPath(const ObjectPath& repositoryPath, const ObjectPath& objectName) {
		Path path = getRepositoryPath(repositoryPath);
		if (not repositoryPath.empty()) {
			path.append("/");
		}
		path.append(objectName);
		return path;
	}

	/**
	 * Starts the transfer requested by TC[23,14] or TC[23,15] only if registration succeeds.
	 * @param message The request positioned at the operation identifier.
	 * @param operationType Whether to copy or move the file.
	 */
	void startFileCopy(Message& message, FileCopyOperation::Type operationType);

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
