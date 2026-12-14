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
	if (not message.assertTC(ServiceType, CreateFile)) {
		return;
	}

	const auto object = readObjectPath(message);
	if (not object || not checkRemainingBytes(message, sizeof(uint32_t) + sizeof(uint8_t))) {
		return;
	}

	const auto fullPath = getFullPath(object->repository, object->name);
	if (not checkNoWildcard(message, fullPath) ||
	    not checkRepository(message, getRepositoryPath(object->repository), ErrorHandler::ObjectDoesNotExist)) {
		return;
	}

	if (message.readUint32() != 0U) {
		ErrorHandler::reportError(message, ErrorHandler::ExecutionStartErrorType::SizeOfFileIsOutOfBounds);
		return;
	}

	const bool isFileLocked = message.readBoolean();

	if (const auto error = Filesystem::createFile(fullPath)) {
		const auto code = *error == Filesystem::Error::FileAlreadyExists
		                      ? ErrorHandler::FileAlreadyExists
		                      : ErrorHandler::UnknownExecutionCompletionError;
		ErrorHandler::reportError(message, code);
		return;
	}

	if (isFileLocked) {
		Filesystem::lockFile(fullPath);
	}
}

void FileManagementService::deleteFile(Message& message) {
	if (not message.assertTC(ServiceType, DeleteFile)) {
		return;
	}

	const auto object = readObjectPath(message);
	if (not object) {
		return;
	}

	const auto fullPath = getFullPath(object->repository, object->name);
	if (not checkNoWildcard(message, fullPath) ||
	    not checkRepository(message, getRepositoryPath(object->repository), ErrorHandler::ObjectPathIsInvalid)) {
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
	if (not message.assertTC(ServiceType, ReportAttributes)) {
		return;
	}

	const auto object = readObjectPath(message);
	if (not object) {
		return;
	}

	const auto fullPath = getFullPath(object->repository, object->name);
	if (not checkNoWildcard(message, fullPath)) {
		return;
	}

	using namespace Filesystem;
	auto fileAttributeResult = getFileAttributes(fullPath);
	if (fileAttributeResult.has_value()) {
		fileAttributeReport(object->repository, object->name, fileAttributeResult.value());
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
	setFileLock(message, LockFile);
}

void FileManagementService::unlockFile(Message& message) {
	setFileLock(message, UnlockFile);
}

void FileManagementService::setFileLock(Message& message, MessageType type) {
	if (not message.assertTC(ServiceType, type)) {
		return;
	}

	const auto object = readObjectPath(message);
	if (not object) {
		return;
	}

	const auto fullPath = getFullPath(object->repository, object->name);
	if (not checkNoWildcard(message, fullPath)) {
		return;
	}

	const auto result = type == LockFile ? Filesystem::lockFile(fullPath) : Filesystem::unlockFile(fullPath);
	if (result) {
		return;
	}
	switch (result.error()) {
		case Filesystem::Error::FileDoesNotExist:
			ErrorHandler::reportError(message, ErrorHandler::ObjectDoesNotExist);
			break;
		case Filesystem::Error::PathLeadsToDirectory:
			ErrorHandler::reportError(message, ErrorHandler::AttemptedAccessModificationOnDirectory);
			break;
		default:
			ErrorHandler::reportError(message, ErrorHandler::UnknownExecutionCompletionError);
			break;
	}
}

void FileManagementService::findFiles(Message& message) {
	if (not message.assertTC(ServiceType, FindFiles)) {
		return;
	}

	const auto repositoryPath = readAndNormalizePath(message);
	ObjectPath searchPattern("");
	if (not repositoryPath || not message.readOctetString(searchPattern)) {
		return;
	}

	const auto repositoryFullPath = getRepositoryPath(*repositoryPath);
	if (not checkNoWildcard(message, repositoryFullPath) ||
	    not checkRepository(message, repositoryFullPath, ErrorHandler::ObjectPathIsInvalid)) {
		return;
	}

	if (not validateSearchPattern(searchPattern).has_value()) {
		ErrorHandler::reportError(message, ErrorHandler::ExecutionStartErrorType::InvalidSearchPattern);
		return;
	}

	Filesystem::FoundFiles foundFiles;
	if (const auto error = Filesystem::findFiles(repositoryFullPath, searchPattern, foundFiles)) {
		reportDirectoryReadError(message, *error);
		return;
	}

	const size_t headerSize = sizeof(uint16_t) + repositoryPath->size() + sizeof(uint16_t) + searchPattern.size() + sizeof(uint8_t);
	const auto& paths = foundFiles.paths;
	const size_t reportSize = std::accumulate(paths.begin(), paths.end(), headerSize, [](size_t size, const auto& path) {
		return size + sizeof(uint16_t) + path.size();
	});
	if (foundFiles.isTruncated || reportSize >= ECSSMaxMessageSize) {
		ErrorHandler::reportError(message, ErrorHandler::ExecutionStartErrorType::ObjectsDoNotFitInReport);
		return;
	}

	foundFilesReport(*repositoryPath, searchPattern, foundFiles);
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
	if (not message.assertTC(ServiceType, CreateDirectory)) {
		return;
	}

	const auto object = readObjectPath(message);
	if (not object) {
		return;
	}

	const auto fullPath = getFullPath(object->repository, object->name);
	if (not checkNoWildcard(message, fullPath) ||
	    not checkRepository(message, getRepositoryPath(object->repository), ErrorHandler::ObjectDoesNotExist)) {
		return;
	}

	if (const auto error = Filesystem::createDirectory(fullPath)) {
		const auto code = *error == Filesystem::Error::DirectoryAlreadyExists
		                      ? ErrorHandler::DirectoryAlreadyExists
		                      : ErrorHandler::UnknownExecutionCompletionError;
		ErrorHandler::reportError(message, code);
	}
}

void FileManagementService::deleteDirectory(Message& message) {
	if (not message.assertTC(ServiceType, DeleteDirectory)) {
		return;
	}

	const auto object = readObjectPath(message);
	if (not object) {
		return;
	}

	const auto fullPath = getFullPath(object->repository, object->name);
	if (not checkNoWildcard(message, fullPath) ||
	    not checkRepository(message, getRepositoryPath(object->repository), ErrorHandler::ObjectPathIsInvalid)) {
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
	if (not message.assertTC(ServiceType, RenameDirectory)) {
		return;
	}

	const auto object = readObjectPath(message);
	if (not object) {
		return;
	}
	const auto newDirectoryName = readAndNormalizePath(message);
	if (not newDirectoryName) {
		return;
	}

	const auto oldFullPath = getFullPath(object->repository, object->name);
	const auto newFullPath = getFullPath(object->repository, *newDirectoryName);
	if (not checkNoWildcard(message, oldFullPath) || not checkNoWildcard(message, newFullPath) ||
	    not checkRepository(message, getRepositoryPath(object->repository), ErrorHandler::ObjectPathIsInvalid)) {
		return;
	}

	if (not isValidObjectName(object->name) || Filesystem::getNodeType(oldFullPath) != Filesystem::NodeType::Directory) {
		ErrorHandler::reportError(message, ErrorHandler::ExecutionStartErrorType::ObjectPathIsInvalid);
		return;
	}

	if (not isValidObjectName(*newDirectoryName) || Filesystem::getNodeType(newFullPath)) {
		ErrorHandler::reportError(message, ErrorHandler::ExecutionStartErrorType::ObjectPathIsInvalid);
		return;
	}

	if (auto renameError = Filesystem::renameDirectory(oldFullPath, newFullPath)) {
		auto error = ErrorHandler::UnknownExecutionCompletionError;
		if (*renameError == Filesystem::Error::DirectoryDoesNotExist) {
			error = ErrorHandler::ObjectDoesNotExist;
		} else if (*renameError == Filesystem::Error::DirectoryContainsLockedFile) {
			error = ErrorHandler::AttemptedRenameOnDirectoryThatContainsLockedFile;
		}
		ErrorHandler::reportError(message, error);
	}
}

void FileManagementService::reportSummaryDirectory(Message& message) {
	if (not message.assertTC(ServiceType, ReportSummaryDirectory)) {
		return;
	}

	const auto repositoryPath = readAndNormalizePath(message);
	if (not repositoryPath) {
		return;
	}

	const auto fullPath = getRepositoryPath(*repositoryPath);
	if (not checkNoWildcard(message, fullPath) ||
	    not checkRepository(message, fullPath, ErrorHandler::ObjectPathIsInvalid)) {
		return;
	}

	const auto result = Filesystem::reportDirectorySummary(fullPath);
	if (not result.has_value()) {
		reportDirectoryReadError(message, result.error());
		return;
	}

	const auto& summary = result.value();
	const size_t headerSize = sizeof(uint16_t) + repositoryPath->size() + sizeof(uint8_t);
	const auto& notifications = summary.notifications;
	const size_t reportSize = std::accumulate(notifications.begin(), notifications.end(), headerSize, [](size_t size, const auto& notification) {
		return size + sizeof(notification.nodeType) + sizeof(uint16_t) + notification.objectName.size();
	});
	if (summary.isTruncated || reportSize >= ECSSMaxMessageSize) {
		ErrorHandler::reportError(message, ErrorHandler::ExecutionStartErrorType::ObjectsDoNotFitInReport);
		return;
	}

	summaryDirectoryReport(*repositoryPath, summary);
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
	updateFileCopyOperations(message, SuspendFileCopyOperation);
}

void FileManagementService::resumeFileCopyOperations(Message& message) {
	updateFileCopyOperations(message, ResumeFileCopyOperation);
}

void FileManagementService::abortFileCopyOperations(Message& message) {
	updateFileCopyOperations(message, AbortFileCopyOperation);
}

void FileManagementService::suspendFileCopyOperationsInPath(Message& message) {
	updateFileCopyOperationsInPath(message, SuspendFileCopyOperationInPath);
}

void FileManagementService::resumeFileCopyOperationsInPath(Message& message) {
	updateFileCopyOperationsInPath(message, ResumeFileCopyOperationInPath);
}

void FileManagementService::abortFileCopyOperationsInPath(Message& message) {
	updateFileCopyOperationsInPath(message, AbortFileCopyOperationInPath);
}

void FileManagementService::updateFileCopyOperations(Message& message, MessageType type) {
	if (not message.assertTC(ServiceType, type) || not checkRemainingBytes(message, sizeof(uint8_t))) {
		return;
	}
	const uint8_t operationCount = message.readUint8();
	if (not checkRemainingBytes(message, operationCount * sizeof(FileCopyOperationId))) {
		return;
	}

	for (uint8_t i = 0; i < operationCount; i++) {
		const auto operationId = message.read<FileCopyOperationId>();
		auto* operation = findFileCopyOperation(operationId);
		if (operation == nullptr) {
			ErrorHandler::reportError(message, ErrorHandler::FileCopyOperationIdNotFound);
			continue;
		}
		applyFileCopyCommand(*operation, type);
	}
}

void FileManagementService::updateFileCopyOperationsInPath(Message& message, MessageType type) {
	if (not message.assertTC(ServiceType, type)) {
		return;
	}

	const auto requestedPath = readAndNormalizePath(message);
	if (not requestedPath) {
		return;
	}

	const auto repositoryPath = getRepositoryPath(*requestedPath);
	bool foundActiveOperation = false;
	for (auto& operation: fileCopyOperations) {
		if (not operation.isActive()) {
			continue;
		}
		foundActiveOperation = true;
		if (operation.involvesRepositoryPath(repositoryPath)) {
			applyFileCopyCommand(operation, type);
		}
	}
	if (type == AbortFileCopyOperationInPath && not foundActiveOperation) {
		ErrorHandler::reportError(message, ErrorHandler::NoActiveFileCopyOperationsFound);
	}
}

void FileManagementService::applyFileCopyCommand(FileCopyOperation& operation, MessageType type) {
	switch (type) {
		case SuspendFileCopyOperation:[[fallthrough]];
		case SuspendFileCopyOperationInPath:
			operation.setState(FileCopyOperation::State::ON_HOLD);
			break;
		case ResumeFileCopyOperation:[[fallthrough]];
		case ResumeFileCopyOperationInPath:
			operation.setState(FileCopyOperation::State::PENDING);
			break;
		case AbortFileCopyOperation:[[fallthrough]];
		case AbortFileCopyOperationInPath:
			failFileCopyOperation(operation, ErrorHandler::FileCopyOperationAborted);
			break;
		default:
			ErrorHandler::reportInternalError(ErrorHandler::OtherMessageType);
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

void FileManagementService::reportDirectoryReadError(const Message& message, Filesystem::Error error) {
	const auto code = error == Filesystem::Error::DirectoryDoesNotExist
	                      ? ErrorHandler::ObjectDoesNotExist
	                      : ErrorHandler::UnknownExecutionCompletionError;
	ErrorHandler::reportError(message, code);
}

bool FileManagementService::checkRemainingBytes(const Message& message, size_t size) {
	const bool fits = message.dataSize <= message.data.size() && message.readPosition + size <= message.dataSize;
	return ErrorHandler::assertRequest(fits, message, ErrorHandler::MessageTooShort);
}

bool FileManagementService::checkNoWildcard(const Message& message, const Path& path) {
	return ErrorHandler::assertRequest(not findWildcardPosition(path), message, ErrorHandler::UnexpectedWildcard);
}

void FileManagementService::collapseRepeatedSlashes(etl::istring& path) {
	size_t length = 0;
	for (const char character: path) {
		if (character != '/' || length == 0 || path[length - 1] != '/') {
			path[length] = character;
			length++;
		}
	}
	path.resize(length);
}

etl::optional<FileManagementService::ObjectPath> FileManagementService::readAndNormalizePath(Message& message) {
	etl::optional<ObjectPath> path;
	path.emplace("");
	if (not message.readOctetString(*path) ||
	    not ErrorHandler::assertRequest(path->find('\0') == ObjectPath::npos, message, ErrorHandler::ObjectPathIsInvalid)) {
		path.reset();
		return path;
	}

	etl::trim_from(*path, "/");
	collapseRepeatedSlashes(*path);
	return path;
}

etl::optional<FileManagementService::ObjectLocation> FileManagementService::readObjectPath(Message& message) {
	etl::optional<ObjectLocation> object;
	const auto repository = readAndNormalizePath(message);
	if (not repository) {
		return object;
	}
	const auto name = readAndNormalizePath(message);
	if (name) {
		object.emplace();
		object->repository = *repository;
		object->name = *name;
	}
	return object;
}

void FileManagementService::startFileCopy(Message& message, const FileCopyOperation::Type operationType) {
	if (not checkRemainingBytes(message, sizeof(FileCopyOperationId))) {
		return;
	}

	const auto operationId = message.read<FileCopyOperationId>();
	const auto source = readObjectPath(message);
	if (not source) {
		return;
	}
	const auto target = readObjectPath(message);
	if (not target) {
		return;
	}

	const auto sourceFullPath = getFullPath(source->repository, source->name);
	const auto targetFullPath = getFullPath(target->repository, target->name);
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

	if (not checkNoWildcard(message, sourceFullPath) || not checkNoWildcard(message, targetFullPath)) {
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
	    not result.has_value()) {
		auto error = ErrorHandler::UnknownExecutionStartError;
		if (result.error() == FileCopyOperation::OperationRegistrationError::MAXIMUM_CONCURRENT_OPERATIONS_REACHED) {
			error = ErrorHandler::MaximumNumberOfFileCopyOperationsReached;
		} else if (result.error() == FileCopyOperation::OperationRegistrationError::OPERATION_ID_ALREADY_EXISTS) {
			error = ErrorHandler::FileCopyOperationIdAlreadyInUse;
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
	auto error = ErrorHandler::fileAccessError(errorType, ErrorHandler::UnknownExecutionCompletionError);
	switch (errorType) {
		case Filesystem::Error::FileAlreadyExists:
			error = ErrorHandler::DestinationFileAlreadyExists;
			break;
		case Filesystem::Error::ReadFailure:
			error = ErrorHandler::FileSystemReadFailure;
			break;
		case Filesystem::Error::WriteFailure:
			error = ErrorHandler::FileSystemWriteFailure;
			break;
		case Filesystem::Error::FailedToDeleteMovedFile:
			error = ErrorHandler::FailedToDeleteMovedFile;
			break;
		default:
			break;
	}
	failFileCopyOperation(*operation, error);
}

void FileManagementService::failFileCopyOperation(FileCopyOperation& operation, const ErrorHandler::ExecutionCompletionErrorType error) {
	ErrorHandler::reportError(operation.requestMessage, error);
	operation.reset();
}
