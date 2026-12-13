#include "Services/FileManagementService.hpp"
#include <algorithm>
#include <etl/string_utilities.h>
#include <numeric>
#include "ErrorHandler.hpp"
#include "Helpers/FilepathValidators.hpp"
#include "Helpers/Filesystem.hpp"
#include "Message.hpp"
#include "ServicePool.hpp"

using namespace FilepathValidators;

void FileManagementService::createFile(Message& message) {
	ObjectPath repositoryPath("");
	ObjectPath fileName("");
	if (not message.assertTC(ServiceType, CreateFile) || not readObjectPath(message, repositoryPath, fileName) ||
	    not ErrorHandler::assertRequest(message.readPosition + sizeof(uint32_t) + sizeof(uint8_t) <= message.dataSize,
	                                    message, ErrorHandler::MessageTooShort)) {
		return;
	}

	const auto fullPath = getFullPath(repositoryPath, fileName);

	if (findWildcardPosition(fullPath)) {
		ErrorHandler::reportError(message, ErrorHandler::ExecutionStartErrorType::UnexpectedWildcard);
		return;
	}

	auto repositoryType = Filesystem::getNodeType(getRepositoryPath(repositoryPath));
	if (not repositoryType) {
		ErrorHandler::reportError(message,
		                          ErrorHandler::ExecutionCompletionErrorType::ObjectDoesNotExist);
		return;
	}

	if (repositoryType.value() != Filesystem::NodeType::Directory) {
		ErrorHandler::reportError(message, ErrorHandler::ExecutionStartErrorType::RepositoryPathLeadsToFile);
		return;
	}

	if (message.readUint32() != 0U) {
		ErrorHandler::reportError(message, ErrorHandler::ExecutionStartErrorType::SizeOfFileIsOutOfBounds);
		return;
	}

	bool const isFileLocked = message.readBoolean();

	if (auto fileCreationError = Filesystem::createFile(fullPath)) {
		switch (fileCreationError.value()) {
			case Filesystem::Error::FileAlreadyExists: {
				ErrorHandler::reportError(message,
				                          ErrorHandler::ExecutionCompletionErrorType::FileAlreadyExists);
				return;
			}
			default: {
				ErrorHandler::reportError(message,
				                          ErrorHandler::ExecutionCompletionErrorType::UnknownExecutionCompletionError);
				return;
			}
		}
	}

	if (isFileLocked) {
		Filesystem::lockFile(fullPath);
	}
}

void FileManagementService::deleteFile(Message& message) {
	ObjectPath repositoryPath("");
	ObjectPath fileName("");
	if (not message.assertTC(ServiceType, DeleteFile) || not readObjectPath(message, repositoryPath, fileName)) {
		return;
	}

	const auto fullPath = getFullPath(repositoryPath, fileName);

	if (findWildcardPosition(fullPath)) {
		ErrorHandler::reportError(message, ErrorHandler::ExecutionStartErrorType::UnexpectedWildcard);
		return;
	}

	auto repositoryType = Filesystem::getNodeType(getRepositoryPath(repositoryPath));
	if (not repositoryType) {
		ErrorHandler::reportError(message,
		                          ErrorHandler::ExecutionStartErrorType::ObjectPathIsInvalid);
		return;
	}

	if (repositoryType.value() != Filesystem::NodeType::Directory) {
		ErrorHandler::reportError(message, ErrorHandler::ExecutionStartErrorType::RepositoryPathLeadsToFile);
		return;
	}

	if (auto fileDeletionError = Filesystem::deleteFile(fullPath)) {
		switch (fileDeletionError.value()) {
			case Filesystem::Error::FileDoesNotExist:
				ErrorHandler::reportError(message, ErrorHandler::ExecutionCompletionErrorType::ObjectDoesNotExist);
				break;
			case Filesystem::Error::PathLeadsToDirectory:
				ErrorHandler::reportError(message, ErrorHandler::ExecutionCompletionErrorType::AttemptedDeleteOnDirectory);
				break;
			case Filesystem::Error::FileIsLocked:
				ErrorHandler::reportError(message, ErrorHandler::ExecutionCompletionErrorType::AttemptedDeleteOnLockedFile);
				break;
			default:
				ErrorHandler::reportError(message, ErrorHandler::ExecutionCompletionErrorType::UnknownFileDeleteError);
				break;
		}
	}
}

void FileManagementService::reportAttributes(Message& message) {
	ObjectPath repositoryPath("");
	ObjectPath fileName("");
	if (not message.assertTC(ServiceType, ReportAttributes) || not readObjectPath(message, repositoryPath, fileName)) {
		return;
	}

	const auto fullPath = getFullPath(repositoryPath, fileName);

	if (findWildcardPosition(fullPath)) {
		ErrorHandler::reportError(message, ErrorHandler::ExecutionStartErrorType::UnexpectedWildcard);
		return;
	}

	using namespace Filesystem;
	auto fileAttributeResult = getFileAttributes(fullPath);
	if (fileAttributeResult.has_value()) {
		fileAttributeReport(repositoryPath, fileName, fileAttributeResult.value());
		return;
	}

	switch (fileAttributeResult.error()) {
		case Error::PathLeadsToDirectory:
			ErrorHandler::reportError(message, ErrorHandler::ExecutionCompletionErrorType::AttemptedReportAttributesOnDirectory);
			break;
		case Error::FileDoesNotExist:
			ErrorHandler::reportError(message, ErrorHandler::ExecutionCompletionErrorType::ObjectDoesNotExist);
			break;
		default:
			ErrorHandler::reportError(message, ErrorHandler::ExecutionCompletionErrorType::UnknownExecutionCompletionError);
			break;
	}
}

void FileManagementService::fileAttributeReport(const ObjectPath& repositoryPath, const ObjectPath& fileName,
                                                const Filesystem::Attributes& attributes) {
	Message report = createTM(MessageType::CreateAttributesReport);

	report.appendOctetString(repositoryPath);
	report.appendOctetString(fileName);
	report.appendUint32(attributes.sizeInBytes);
	report.appendBoolean(attributes.isLocked);

	handleMessage(report);
}

void FileManagementService::lockFile(Message& message) {
	ObjectPath repositoryPath("");
	ObjectPath fileName("");
	if (not message.assertTC(ServiceType, LockFile) || not readObjectPath(message, repositoryPath, fileName)) {
		return;
	}

	const auto fullPath = getFullPath(repositoryPath, fileName);

	if (findWildcardPosition(fullPath)) {
		ErrorHandler::reportError(message, ErrorHandler::ExecutionStartErrorType::UnexpectedWildcard);
		return;
	}

	if (auto result = Filesystem::lockFile(fullPath); !result.has_value()) {
		ErrorHandler::ExecutionCompletionErrorType error; // NOLINT(cppcoreguidelines-init-variables)
		switch (result.error()) {
			case Filesystem::Error::FileDoesNotExist: {
				error = ErrorHandler::ExecutionCompletionErrorType::ObjectDoesNotExist;
				break;
			}
			case Filesystem::Error::PathLeadsToDirectory: {
				error = ErrorHandler::ExecutionCompletionErrorType::AttemptedAccessModificationOnDirectory;
				break;
			}
			default: {
				error = ErrorHandler::ExecutionCompletionErrorType::UnknownExecutionCompletionError;
				break;
			}
		}
		ErrorHandler::reportError(message, error);
	}
}

void FileManagementService::unlockFile(Message& message) {
	ObjectPath repositoryPath("");
	ObjectPath fileName("");
	if (not message.assertTC(ServiceType, UnlockFile) || not readObjectPath(message, repositoryPath, fileName)) {
		return;
	}

	const auto fullPath = getFullPath(repositoryPath, fileName);

	if (findWildcardPosition(fullPath)) {
		ErrorHandler::reportError(message, ErrorHandler::ExecutionStartErrorType::UnexpectedWildcard);
		return;
	}

	if (auto result = Filesystem::unlockFile(fullPath); !result.has_value()) {
		ErrorHandler::ExecutionCompletionErrorType error; // NOLINT(cppcoreguidelines-init-variables)
		switch (result.error()) {
			case Filesystem::Error::FileDoesNotExist: {
				error = ErrorHandler::ExecutionCompletionErrorType::ObjectDoesNotExist;
				break;
			}
			case Filesystem::Error::PathLeadsToDirectory: {
				error = ErrorHandler::ExecutionCompletionErrorType::AttemptedAccessModificationOnDirectory;
				break;
			}
			default: {
				error = ErrorHandler::ExecutionCompletionErrorType::UnknownExecutionCompletionError;
				break;
			}
		}
		ErrorHandler::reportError(message, error);
	}
}

void FileManagementService::findFiles(Message& message) {
	ObjectPath repositoryPath("");
	ObjectPath searchPattern("");

	// Normalizing the search pattern would hide a leading or trailing slash from validateSearchPattern().
	if (not message.assertTC(ServiceType, FindFiles) || not readAndNormalizePath(message, repositoryPath) ||
	    not message.readOctetString(searchPattern)) {
		return;
	}

	const auto repositoryFullPath = getRepositoryPath(repositoryPath);

	if (findWildcardPosition(repositoryFullPath)) {
		ErrorHandler::reportError(message, ErrorHandler::ExecutionStartErrorType::UnexpectedWildcard);
		return;
	}

	const auto repositoryType = Filesystem::getNodeType(repositoryFullPath);
	if (not repositoryType) {
		ErrorHandler::reportError(message, ErrorHandler::ExecutionStartErrorType::ObjectPathIsInvalid);
		return;
	}

	if (repositoryType.value() != Filesystem::NodeType::Directory) {
		ErrorHandler::reportError(message, ErrorHandler::ExecutionStartErrorType::RepositoryPathLeadsToFile);
		return;
	}

	if (not validateSearchPattern(searchPattern).has_value()) {
		ErrorHandler::reportError(message, ErrorHandler::ExecutionStartErrorType::InvalidSearchPattern);
		return;
	}

	Filesystem::FoundFiles foundFiles;
	if (auto fileSearchError = Filesystem::findFiles(repositoryFullPath, searchPattern, foundFiles)) {
		switch (fileSearchError.value()) {
			case Filesystem::Error::DirectoryDoesNotExist:
				ErrorHandler::reportError(message, ErrorHandler::ExecutionCompletionErrorType::ObjectDoesNotExist);
				break;
			default:
				ErrorHandler::reportError(message, ErrorHandler::ExecutionCompletionErrorType::UnknownExecutionCompletionError);
				break;
		}
		return;
	}

	const size_t headerSize = sizeof(uint16_t) + repositoryPath.size() + sizeof(uint16_t) + searchPattern.size() + sizeof(uint8_t);
	const auto& paths = foundFiles.paths;
	const size_t reportSize = std::accumulate(paths.begin(), paths.end(), headerSize, [](size_t size, const auto& path) {
		return size + sizeof(uint16_t) + path.size();
	});
	if (foundFiles.isTruncated || reportSize >= ECSSMaxMessageSize) {
		ErrorHandler::reportError(message, ErrorHandler::ExecutionStartErrorType::ObjectsDoNotFitInReport);
		return;
	}

	foundFilesReport(repositoryPath, searchPattern, foundFiles);
}

void FileManagementService::foundFilesReport(const ObjectPath& repositoryPath, const ObjectPath& searchPattern,
                                             const Filesystem::FoundFiles& foundFiles) {
	Message report = createTM(FoundFilesReport);
	report.appendOctetString(repositoryPath);
	report.appendOctetString(searchPattern);
	report.appendUint8(static_cast<uint8_t>(foundFiles.paths.size()));
	for (const auto& path: foundFiles.paths) {
		report.appendOctetString(path);
	}

	handleMessage(report);
}

void FileManagementService::createDirectory(Message& message) {
	ObjectPath repositoryPath("");
	ObjectPath directoryPath("");
	if (not message.assertTC(ServiceType, CreateDirectory) ||
	    not readObjectPath(message, repositoryPath, directoryPath)) {
		return;
	}

	const auto fullPath = getFullPath(repositoryPath, directoryPath);

	if (findWildcardPosition(fullPath)) {
		ErrorHandler::reportError(message, ErrorHandler::ExecutionStartErrorType::UnexpectedWildcard);
		return;
	}

	auto repositoryType = Filesystem::getNodeType(getRepositoryPath(repositoryPath));
	if (not repositoryType) {
		ErrorHandler::reportError(message,
		                          ErrorHandler::ExecutionCompletionErrorType::ObjectDoesNotExist);
		return;
	}

	if (repositoryType.value() != Filesystem::NodeType::Directory) {
		ErrorHandler::reportError(message, ErrorHandler::ExecutionStartErrorType::RepositoryPathLeadsToFile);
		return;
	}

	if (auto fileCreationError = Filesystem::createDirectory(fullPath)) {
		switch (fileCreationError.value()) {
			case Filesystem::Error::DirectoryAlreadyExists: {
				ErrorHandler::reportError(message,
				                          ErrorHandler::ExecutionCompletionErrorType::DirectoryAlreadyExists);
				return;
			}
			default: {
				ErrorHandler::reportError(message,
				                          ErrorHandler::ExecutionCompletionErrorType::UnknownExecutionCompletionError);
				return;
			}
		}
	}
}

void FileManagementService::deleteDirectory(Message& message) {
	ObjectPath repositoryPath("");
	ObjectPath directoryPath("");
	if (not message.assertTC(ServiceType, DeleteDirectory) ||
	    not readObjectPath(message, repositoryPath, directoryPath)) {
		return;
	}

	const auto fullPath = getFullPath(repositoryPath, directoryPath);

	if (findWildcardPosition(fullPath)) {
		ErrorHandler::reportError(message, ErrorHandler::ExecutionStartErrorType::UnexpectedWildcard);
		return;
	}

	auto repositoryType = Filesystem::getNodeType(getRepositoryPath(repositoryPath));
	if (not repositoryType) {
		ErrorHandler::reportError(message,
		                          ErrorHandler::ExecutionStartErrorType::ObjectPathIsInvalid);
		return;
	}

	if (repositoryType.value() != Filesystem::NodeType::Directory) {
		ErrorHandler::reportError(message, ErrorHandler::ExecutionStartErrorType::RepositoryPathLeadsToFile);
		return;
	}

	if (auto fileDeletionError = Filesystem::deleteDirectory(fullPath)) {
		switch (fileDeletionError.value()) {
			case Filesystem::Error::DirectoryDoesNotExist:
				ErrorHandler::reportError(message, ErrorHandler::ExecutionCompletionErrorType::ObjectDoesNotExist);
				break;
			case Filesystem::Error::DirectoryIsNotEmpty:
				ErrorHandler::reportError(message, ErrorHandler::ExecutionCompletionErrorType::AttemptedDeleteNonEmptyDirectory);
				break;
			default:
				ErrorHandler::reportError(message, ErrorHandler::ExecutionCompletionErrorType::UnknownExecutionCompletionError);
				break;
		}
	}
}

void FileManagementService::renameDirectory(Message& message) {
	ObjectPath repositoryPath("");
	ObjectPath oldDirectoryName("");
	ObjectPath newDirectoryName("");
	if (not message.assertTC(ServiceType, RenameDirectory) ||
	    not readObjectPath(message, repositoryPath, oldDirectoryName) ||
	    not readAndNormalizePath(message, newDirectoryName)) {
		return;
	}

	const auto oldFullPath = getFullPath(repositoryPath, oldDirectoryName);
	const auto newFullPath = getFullPath(repositoryPath, newDirectoryName);

	if (findWildcardPosition(oldFullPath) || findWildcardPosition(newFullPath)) {
		ErrorHandler::reportError(message, ErrorHandler::ExecutionStartErrorType::UnexpectedWildcard);
		return;
	}

	auto repositoryType = Filesystem::getNodeType(getRepositoryPath(repositoryPath));
	if (not repositoryType) {
		ErrorHandler::reportError(message, ErrorHandler::ExecutionStartErrorType::ObjectPathIsInvalid);
		return;
	}

	if (repositoryType.value() != Filesystem::NodeType::Directory) {
		ErrorHandler::reportError(message, ErrorHandler::ExecutionStartErrorType::RepositoryPathLeadsToFile);
		return;
	}

	if (not isValidObjectName(oldDirectoryName) || Filesystem::getNodeType(oldFullPath) != Filesystem::NodeType::Directory) {
		ErrorHandler::reportError(message, ErrorHandler::ExecutionStartErrorType::ObjectPathIsInvalid);
		return;
	}

	if (not isValidObjectName(newDirectoryName) || Filesystem::getNodeType(newFullPath)) {
		ErrorHandler::reportError(message, ErrorHandler::ExecutionStartErrorType::ObjectPathIsInvalid);
		return;
	}

	if (auto renameError = Filesystem::renameDirectory(oldFullPath, newFullPath)) {
		ErrorHandler::ExecutionCompletionErrorType error; // NOLINT(cppcoreguidelines-init-variables)
		switch (renameError.value()) {
			case Filesystem::Error::DirectoryDoesNotExist: {
				error = ErrorHandler::ExecutionCompletionErrorType::ObjectDoesNotExist;
				break;
			}
			case Filesystem::Error::DirectoryContainsLockedFile: {
				error = ErrorHandler::ExecutionCompletionErrorType::AttemptedRenameOnDirectoryThatContainsLockedFile;
				break;
			}
			default: {
				error = ErrorHandler::ExecutionCompletionErrorType::UnknownExecutionCompletionError;
				break;
			}
		}
		ErrorHandler::reportError(message, error);
	}
}

void FileManagementService::reportSummaryDirectory(Message& message) {
	ObjectPath repositoryPath("");
	if (not message.assertTC(ServiceType, ReportSummaryDirectory) ||
	    not readAndNormalizePath(message, repositoryPath)) {
		return;
	}

	const auto fullPath = getRepositoryPath(repositoryPath);

	if (findWildcardPosition(fullPath)) {
		ErrorHandler::reportError(message, ErrorHandler::ExecutionStartErrorType::UnexpectedWildcard);
		return;
	}

	const auto repositoryType = Filesystem::getNodeType(fullPath);
	if (not repositoryType) {
		ErrorHandler::reportError(message, ErrorHandler::ExecutionStartErrorType::ObjectPathIsInvalid);
		return;
	}

	if (repositoryType.value() != Filesystem::NodeType::Directory) {
		ErrorHandler::reportError(message, ErrorHandler::ExecutionStartErrorType::RepositoryPathLeadsToFile);
		return;
	}

	Filesystem::DirectoryContentSummary summary;
	if (auto summaryError = Filesystem::reportDirectorySummary(fullPath, summary)) {
		ErrorHandler::ExecutionCompletionErrorType error; // NOLINT(cppcoreguidelines-init-variables)
		switch (summaryError.value()) {
			case Filesystem::Error::DirectoryDoesNotExist: {
				error = ErrorHandler::ExecutionCompletionErrorType::ObjectDoesNotExist;
				break;
			}
			default: {
				error = ErrorHandler::ExecutionCompletionErrorType::UnknownExecutionCompletionError;
				break;
			}
		}
		ErrorHandler::reportError(message, error);
		return;
	}

	const size_t headerSize = sizeof(uint16_t) + repositoryPath.size() + sizeof(uint8_t);
	const auto& notifications = summary.notifications;
	const size_t reportSize = std::accumulate(notifications.begin(), notifications.end(), headerSize, [](size_t size, const auto& notification) {
		return size + sizeof(notification.nodeType) + sizeof(uint16_t) + notification.objectName.size();
	});
	if (summary.isTruncated || reportSize >= ECSSMaxMessageSize) {
		ErrorHandler::reportError(message, ErrorHandler::ExecutionStartErrorType::ObjectsDoNotFitInReport);
		return;
	}

	summaryDirectoryReport(repositoryPath, summary);
}

void FileManagementService::summaryDirectoryReport(const ObjectPath& repositoryPath,
                                                   const Filesystem::DirectoryContentSummary& summary) {
	Message report = createTM(SummaryDirectoryReport);
	report.appendOctetString(repositoryPath);
	report.appendUint8(static_cast<uint8_t>(summary.notifications.size()));
	for (const auto& notification: summary.notifications) {
		report.appendUint8(static_cast<uint8_t>(notification.nodeType));
		report.appendOctetString(notification.objectName);
	}

	handleMessage(report);
}

void FileManagementService::copyFile(Message& message) {
	if (not message.assertTC(ServiceType, CopyFile)) {
		return;
	}
	startFileCopy(message, FileCopyOperation::Type::COPY);
}

void FileManagementService::moveFile(Message& message) {
	if (not message.assertTC(ServiceType, MoveFile)) {
		return;
	}
	startFileCopy(message, FileCopyOperation::Type::MOVE);
}

void FileManagementService::suspendFileCopyOperations(Message& message) {
	if (not message.assertTC(ServiceType, SuspendFileCopyOperation)) {
		return;
	}
	const uint8_t operationCount = message.readUint8();
	for (uint8_t i = 0; i < operationCount; i++) {
		const auto operationId = message.read<FileCopyOperationId>();
		FileCopyOperation* operation = findFileCopyOperation(operationId);
		if (operation == nullptr) {
			ErrorHandler::reportError(message, ErrorHandler::ExecutionStartErrorType::FileCopyOperationIdNotFound);
			continue;
		}
		operation->setState(FileCopyOperation::State::ON_HOLD);
	}
}

void FileManagementService::resumeFileCopyOperations(Message& message) {
	if (not message.assertTC(ServiceType, ResumeFileCopyOperation)) {
		return;
	}
	const uint8_t operationCount = message.readUint8();
	for (uint8_t i = 0; i < operationCount; i++) {
		const auto operationId = message.read<FileCopyOperationId>();
		FileCopyOperation* operation = findFileCopyOperation(operationId);
		if (operation == nullptr) {
			ErrorHandler::reportError(message, ErrorHandler::ExecutionStartErrorType::FileCopyOperationIdNotFound);
			continue;
		}
		operation->setState(FileCopyOperation::State::PENDING);
	}
}

void FileManagementService::abortFileCopyOperations(Message& message) {
	if (not message.assertTC(ServiceType, AbortFileCopyOperation)) {
		return;
	}
	const uint8_t operationCount = message.readUint8();
	for (uint8_t i = 0; i < operationCount; i++) {
		const auto operationId = message.read<FileCopyOperationId>();
		FileCopyOperation* operation = findFileCopyOperation(operationId);
		if (operation == nullptr) {
			ErrorHandler::reportError(message, ErrorHandler::ExecutionStartErrorType::FileCopyOperationIdNotFound);
			continue;
		}
		failFileCopyOperation(*operation, ErrorHandler::ExecutionCompletionErrorType::FileCopyOperationAborted);
	}
}

void FileManagementService::suspendFileCopyOperationsInPath(Message& message) {
	ObjectPath requestedPath("");
	if (not message.assertTC(ServiceType, SuspendFileCopyOperationInPath) ||
	    not readAndNormalizePath(message, requestedPath)) {
		return;
	}

	const auto repositoryPath = getRepositoryPath(requestedPath);
	for (auto& operation: fileCopyOperations) {
		if (operation.involvesRepositoryPath(repositoryPath)) {
			operation.setState(FileCopyOperation::State::ON_HOLD);
		}
	}
}

void FileManagementService::resumeFileCopyOperationsInPath(Message& message) {
	ObjectPath requestedPath("");
	if (not message.assertTC(ServiceType, ResumeFileCopyOperationInPath) ||
	    not readAndNormalizePath(message, requestedPath)) {
		return;
	}

	const auto repositoryPath = getRepositoryPath(requestedPath);
	for (auto& operation: fileCopyOperations) {
		if (operation.involvesRepositoryPath(repositoryPath)) {
			operation.setState(FileCopyOperation::State::PENDING);
		}
	}
}

void FileManagementService::abortFileCopyOperationsInPath(Message& message) {
	ObjectPath requestedPath("");
	if (not message.assertTC(ServiceType, AbortFileCopyOperationInPath) ||
	    not readAndNormalizePath(message, requestedPath)) {
		return;
	}

	const auto repositoryPath = getRepositoryPath(requestedPath);
	bool foundOngoingOperation = false;
	for (auto& operation: fileCopyOperations) {
		if (not operation.isActive()) {
			continue;
		}
		foundOngoingOperation = true;
		if (operation.involvesRepositoryPath(repositoryPath)) {
			failFileCopyOperation(operation, ErrorHandler::ExecutionCompletionErrorType::FileCopyOperationAborted);
		}
	}
	if (not foundOngoingOperation) {
		ErrorHandler::reportError(message, ErrorHandler::ExecutionStartErrorType::NoActiveFileCopyOperationsFound);
	}
}

void FileManagementService::enablePeriodicFileCopyStatusReporting(Message& message) {
	if (not message.assertTC(ServiceType, EnablePeriodicReportingOfFileCopy)) {
		return;
	}
	const uint16_t intervalMs = message.readUint16();
	if (intervalMs < MinFileCopyReportingIntervalMs || intervalMs > MaxFileCopyReportingIntervalMs) {
		ErrorHandler::reportError(message, ErrorHandler::ExecutionStartErrorType::InvalidReportingInterval);
		return;
	}
	fileCopyReportingIntervalMs = intervalMs;
	periodicFileCopyReportingEnabled = true;
}

void FileManagementService::disablePeriodicFileCopyStatusReporting(const Message& message) {
	if (not message.assertTC(ServiceType, DisablePeriodicReportingOfFileCopy)) {
		return;
	}
	periodicFileCopyReportingEnabled = false;
}

void FileManagementService::collapseRepeatedSlashes(etl::istring& path) {
	if (path.find("//") == etl::istring::npos) {
		return;
	}

	size_t length = 0;
	bool previousWasSlash = false;
	for (const char character: path) {
		const bool isSlash = character == '/';
		if (not isSlash || not previousWasSlash) {
			path[length] = character;
			length++;
		}
		previousWasSlash = isSlash;
	}
	path.resize(length);
}

bool FileManagementService::readAndNormalizePath(Message& message, ObjectPath& path) {
	// Treating a failed read as an empty path would let a truncated TC[23,21] abort every active copy.
	if (not message.readOctetString(path)) {
		return false;
	}

	etl::trim_from(path, "/");
	collapseRepeatedSlashes(path);
	return true;
}

void FileManagementService::startFileCopy(Message& message, const FileCopyOperation::Type operationType) {
	if (not ErrorHandler::assertRequest(message.readPosition + sizeof(FileCopyOperationId) <= message.dataSize,
	                                    message, ErrorHandler::MessageTooShort)) {
		return;
	}

	const auto operationId = message.read<FileCopyOperationId>();
	ObjectPath repositoryPath("");
	ObjectPath fileName("");
	if (not readObjectPath(message, repositoryPath, fileName)) {
		return;
	}
	const auto sourceFullPath = getFullPath(repositoryPath, fileName);

	// Reuse the buffers for the target to avoid keeping four path fields on the stack.
	if (not readObjectPath(message, repositoryPath, fileName)) {
		return;
	}
	const auto targetFullPath = getFullPath(repositoryPath, fileName);

	if (validateFileCopyOperationRegistration(message, operationId, sourceFullPath, targetFullPath, operationType)) {
		Filesystem::startFileCopyOperation(operationId);
	}
}

bool FileManagementService::validateFileCopyOperationRegistration(
	const Message& message,
	const FileCopyOperationId operationId,
	const Filesystem::Path& sourceFullPath,
	const Filesystem::Path& targetFullPath,
	const FileCopyOperation::Type operationType) {

	if (findWildcardPosition(sourceFullPath) || findWildcardPosition(targetFullPath)) {
		ErrorHandler::reportError(message, ErrorHandler::ExecutionStartErrorType::UnexpectedWildcard);
		return false;
	}

	const auto sourceRepositoryType = Filesystem::getNodeType(sourceFullPath);
	if (not sourceRepositoryType) {
		ErrorHandler::reportError(message, ErrorHandler::ExecutionStartErrorType::ObjectPathIsInvalid);
		return false;
	}

	if (sourceRepositoryType.value() == Filesystem::NodeType::Directory) {
		ErrorHandler::reportError(message, ErrorHandler::ExecutionStartErrorType::FileCopyOperationRequestedOnDirectory);
		return false;
	}

	if (not Filesystem::copyOperationInvolvesLocalPath(sourceFullPath, targetFullPath)) {
		ErrorHandler::reportError(message, ErrorHandler::ExecutionStartErrorType::FileCopyOperationRequestedFromRemoteToRemoteRepository);
		return false;
	}

	if (operationType == FileCopyOperation::Type::MOVE && Filesystem::FileLockStatus::Locked == Filesystem::getFileLockStatus(sourceFullPath)) {
		ErrorHandler::reportError(message, ErrorHandler::ExecutionStartErrorType::FileCopyOperationRequestedOnLockedFile);
		return false;
	}

	if (const auto result = addFileCopyOperation(operationId, sourceFullPath, targetFullPath, operationType, message);
		!result.has_value()) {
		ErrorHandler::ExecutionStartErrorType error; // NOLINT(cppcoreguidelines-init-variables)
		switch (result.error()) {
			case FileCopyOperation::OperationRegistrationError::MAXIMUM_CONCURRENT_OPERATIONS_REACHED: {
				error = ErrorHandler::ExecutionStartErrorType::MaximumNumberOfFileCopyOperationsReached;
				break;
			}
			case FileCopyOperation::OperationRegistrationError::OPERATION_ID_ALREADY_EXISTS: {
				error = ErrorHandler::ExecutionStartErrorType::FileCopyOperationIdAlreadyInUse;
				break;
			}
			default: {
				error = ErrorHandler::ExecutionStartErrorType::UnknownExecutionStartError;
				break;
			}
		}
		ErrorHandler::reportError(message, error);
		return false;
	}
	return true;
}

void FileManagementService::generateFileCopyStatusReport() {
	Message report = createTM(FileCopyStatusReport);
	const auto ongoingCount = std::count_if(fileCopyOperations.begin(), fileCopyOperations.end(), [](const FileCopyOperation& operation) {
		return operation.isActive();
	});
	report.appendUint8(static_cast<uint8_t>(ongoingCount));
	for (const auto& operation: fileCopyOperations) {
		if (operation.isActive()) {
			report.append<FileCopyOperationId>(operation.operationId);
			report.appendUint8(static_cast<uint8_t>(operation.state));
			report.appendUint8(operation.getProgressPercentage());
		}
	}
	handleMessage(report);
}

uint32_t FileManagementService::getUnallocatedMemory() {
	return Filesystem::getUnallocatedMemory();
}

void FileManagementService::execute(Message& message) {
	switch (message.messageType) {
		case CreateFile:
			createFile(message);
			break;
		case DeleteFile:
			deleteFile(message);
			break;
		case ReportAttributes:
			reportAttributes(message);
			break;
		case LockFile:
			lockFile(message);
			break;
		case UnlockFile:
			unlockFile(message);
			break;
		case FindFiles:
			findFiles(message);
			break;
		case CreateDirectory:
			createDirectory(message);
			break;
		case DeleteDirectory:
			deleteDirectory(message);
			break;
		case RenameDirectory:
			renameDirectory(message);
			break;
		case ReportSummaryDirectory:
			reportSummaryDirectory(message);
			break;
		case CopyFile:
			copyFile(message);
			break;
		case MoveFile:
			moveFile(message);
			break;
		case SuspendFileCopyOperation:
			suspendFileCopyOperations(message);
			break;
		case ResumeFileCopyOperation:
			resumeFileCopyOperations(message);
			break;
		case AbortFileCopyOperation:
			abortFileCopyOperations(message);
			break;
		case SuspendFileCopyOperationInPath:
			suspendFileCopyOperationsInPath(message);
			break;
		case ResumeFileCopyOperationInPath:
			resumeFileCopyOperationsInPath(message);
			break;
		case AbortFileCopyOperationInPath:
			abortFileCopyOperationsInPath(message);
			break;
		case EnablePeriodicReportingOfFileCopy:
			enablePeriodicFileCopyStatusReporting(message);
			break;
		case DisablePeriodicReportingOfFileCopy:
			disablePeriodicFileCopyStatusReporting(message);
			break;
		default:
			ErrorHandler::reportInternalError(ErrorHandler::OtherMessageType);
	}
}

FileManagementService::FileCopyOperation* FileManagementService::findFileCopyOperation(const FileCopyOperationId operationId) {
	for (auto& operation: fileCopyOperations) {
		if (operation.isActive() && operation.operationId == operationId) {
			return &operation;
		}
	}
	return nullptr;
}

etl::expected<void, FileManagementService::FileCopyOperation::OperationRegistrationError> FileManagementService::addFileCopyOperation(const FileCopyOperationId operationId,
											   const Path& sourcePath,
											   const Path& targetPath,
											   const FileCopyOperation::Type type,
											   const Message& message) {
	if (findFileCopyOperation(operationId) != nullptr) {
		return etl::unexpected(FileCopyOperation::OperationRegistrationError::OPERATION_ID_ALREADY_EXISTS);
	}
	auto* idleSlot = std::find_if(fileCopyOperations.begin(), fileCopyOperations.end(), [](const FileCopyOperation& operation) {
		return not operation.isActive();
	});
	if (idleSlot == fileCopyOperations.end()) {
		return etl::unexpected(FileCopyOperation::OperationRegistrationError::MAXIMUM_CONCURRENT_OPERATIONS_REACHED);
	}
	idleSlot->initialize(operationId, sourcePath, targetPath, type, message);
	return {};
}

bool FileManagementService::setOperationState(const FileCopyOperationId operationId, const FileCopyOperation::State newState) {
	FileCopyOperation* operation = findFileCopyOperation(operationId);
	if (operation == nullptr) {
		return false;
	}
	return operation->setState(newState);
}

bool FileManagementService::hasFileCopyOperationInState(const FileCopyOperation::State state) const {
	return std::any_of(fileCopyOperations.begin(), fileCopyOperations.end(), [state](const FileCopyOperation& operation) {
		return operation.state == state;
	});
}

bool FileManagementService::updateOperationProgress(const FileCopyOperationId operationId, const uint32_t bytesTransferred,
                                                    const uint32_t totalBytes) {
	FileCopyOperation* operation = findFileCopyOperation(operationId);
	if (operation == nullptr) {
		return false;
	}
	if (operation->state == FileCopyOperation::State::PENDING) {
		operation->setState(FileCopyOperation::State::IN_PROGRESS);
	}
	operation->bytesTransferred = bytesTransferred;
	operation->totalBytes = totalBytes;
	return true;
}

void FileManagementService::notifyOperationSuccess(const FileCopyOperationId operationId) {
	FileCopyOperation* operation = findFileCopyOperation(operationId);
	if (operation == nullptr) {
		return;
	}
#ifdef SERVICE_REQUESTVERIFICATION
	Services.requestVerification.successCompletionExecutionVerification(operation->requestMessage);
#endif
	operation->reset();
}

void FileManagementService::notifyOperationFailure(const FileCopyOperationId operationId, const Filesystem::Error errorType) {
	FileCopyOperation* operation = findFileCopyOperation(operationId);
	if (operation == nullptr) {
		return;
	}
	ErrorHandler::ExecutionCompletionErrorType error; // NOLINT(cppcoreguidelines-init-variables)
	switch (errorType) {
		case Filesystem::Error::FileAlreadyExists:
			error = ErrorHandler::ExecutionCompletionErrorType::DestinationFileAlreadyExists;
			break;
		case Filesystem::Error::ReadFailure:
			error = ErrorHandler::ExecutionCompletionErrorType::FileSystemReadFailure;
			break;
		case Filesystem::Error::WriteFailure:
			error = ErrorHandler::ExecutionCompletionErrorType::FileSystemWriteFailure;
			break;
		case Filesystem::Error::CommunicationFailure:
			error = ErrorHandler::ExecutionCompletionErrorType::FileSystemCommunicationFailure;
			break;
		case Filesystem::Error::InsufficientSpace:
			error = ErrorHandler::ExecutionCompletionErrorType::FileSystemInsufficientSpace;
			break;
		case Filesystem::Error::FailedToDeleteMovedFile:
			error = ErrorHandler::ExecutionCompletionErrorType::FailedToDeleteMovedFile;
			break;
		default:
			error = ErrorHandler::ExecutionCompletionErrorType::UnknownExecutionCompletionError;
			break;
	}
	failFileCopyOperation(*operation, error);
}

void FileManagementService::failFileCopyOperation(FileCopyOperation& operation, const ErrorHandler::ExecutionCompletionErrorType error) {
	ErrorHandler::reportError(operation.requestMessage, error);
	operation.reset();
}
