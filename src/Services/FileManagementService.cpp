#include "Services/FileManagementService.hpp"
#include <numeric>
#include "ErrorHandler.hpp"
#include "Helpers/FilepathValidators.hpp"
#include "Helpers/Filesystem.hpp"
#include "Message.hpp"

using namespace FilepathValidators;

void FileManagementService::createFile(Message& message) {
	message.assertTC(ServiceType, CreateFile);

	auto repositoryPath = message.readOctetString<Filesystem::ObjectPathSize>();
	auto fileName = message.readOctetString<Filesystem::ObjectPathSize>();
	auto fullPath = getFullPath(repositoryPath, fileName);

	if (findWildcardPosition(fullPath)) {
		ErrorHandler::reportError(message, ErrorHandler::ExecutionStartErrorType::UnexpectedWildcard);
		return;
	}

	auto repositoryType = Filesystem::getNodeType(repositoryPath);
	if (not repositoryType) {
		ErrorHandler::reportError(message,
		                          ErrorHandler::ExecutionCompletionErrorType::ObjectDoesNotExist);
		return;
	}

	if (repositoryType.value() != Filesystem::NodeType::Directory) {
		ErrorHandler::reportError(message, ErrorHandler::ExecutionStartErrorType::RepositoryPathLeadsToFile);
		return;
	}

	uint32_t const maxFileSizeBytes = message.readUint32();
	if (maxFileSizeBytes > MaxPossibleFileSizeBytes) {
		ErrorHandler::reportError(message, ErrorHandler::ExecutionStartErrorType::SizeOfFileIsOutOfBounds);
		return;
	}

	bool const isFileLocked = message.readBoolean();

	if (auto fileCreationError = Filesystem::createFile(fullPath)) {
		switch (fileCreationError.value()) {
			case Filesystem::FileCreationError::FileAlreadyExists: {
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
	message.assertTC(ServiceType, DeleteFile);

	auto repositoryPath = message.readOctetString<Filesystem::ObjectPathSize>();
	auto fileName = message.readOctetString<Filesystem::ObjectPathSize>();
	auto fullPath = getFullPath(repositoryPath, fileName);

	if (findWildcardPosition(fullPath)) {
		ErrorHandler::reportError(message, ErrorHandler::ExecutionStartErrorType::UnexpectedWildcard);
		return;
	}

	auto repositoryType = Filesystem::getNodeType(repositoryPath);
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
		using Filesystem::FileDeletionError;
		switch (fileDeletionError.value()) {
			case FileDeletionError::FileDoesNotExist:
				ErrorHandler::reportError(message, ErrorHandler::ExecutionCompletionErrorType::ObjectDoesNotExist);
				break;
			case FileDeletionError::PathLeadsToDirectory:
				ErrorHandler::reportError(message, ErrorHandler::ExecutionCompletionErrorType::AttemptedDeleteOnDirectory);
				break;
			case FileDeletionError::FileIsLocked:
				ErrorHandler::reportError(message, ErrorHandler::ExecutionCompletionErrorType::AttemptedDeleteOnLockedFile);
				break;
			default:
				ErrorHandler::reportError(message, ErrorHandler::ExecutionCompletionErrorType::UnknownFileDeleteError);
				break;
		}
	}
}

void FileManagementService::reportAttributes(Message& message) {
	message.assertTC(ServiceType, ReportAttributes);

	auto repositoryPath = message.readOctetString<Filesystem::ObjectPathSize>();
	auto fileName = message.readOctetString<Filesystem::ObjectPathSize>();
	auto fullPath = getFullPath(repositoryPath, fileName);

	if (findWildcardPosition(fullPath)) {
		ErrorHandler::reportError(message, ErrorHandler::ExecutionStartErrorType::UnexpectedWildcard);
		return;
	}

	using namespace Filesystem;
	auto fileAttributeResult = getFileAttributes(fullPath);
	if (fileAttributeResult.is_value()) {
		fileAttributeReport(repositoryPath, fileName, fileAttributeResult.value());
		return;
	}

	switch (fileAttributeResult.error()) {
		case FileAttributeError::PathLeadsToDirectory:
			ErrorHandler::reportError(message, ErrorHandler::ExecutionCompletionErrorType::AttemptedReportAttributesOnDirectory);
			break;
		case FileAttributeError::FileDoesNotExist:
			ErrorHandler::reportError(message, ErrorHandler::ExecutionCompletionErrorType::ObjectDoesNotExist);
			break;
		default:
			ErrorHandler::reportError(message, ErrorHandler::ExecutionCompletionErrorType::UnknownExecutionCompletionError);
			break;
	}
}

void FileManagementService::fileAttributeReport(const ObjectPath& repositoryPath, const ObjectPath& fileName, const Filesystem::Attributes& attributes) {
	Message report = createTM(MessageType::CreateAttributesReport);

	report.appendOctetString(repositoryPath);
	report.appendOctetString(fileName);
	report.appendUint32(attributes.sizeInBytes);
	report.appendBoolean(attributes.isLocked);

	handleMessage(report);
}

void FileManagementService::lockFile(Message& message) {
	if (not message.assertTC(ServiceType, LockFile)) {
		return;
	}

	auto repositoryPath = message.readOctetString<Filesystem::ObjectPathSize>();
	auto fileName = message.readOctetString<Filesystem::ObjectPathSize>();
	auto fullPath = getFullPath(repositoryPath, fileName);

	if (findWildcardPosition(fullPath)) {
		ErrorHandler::reportError(message, ErrorHandler::ExecutionStartErrorType::UnexpectedWildcard);
		return;
	}

	if (auto result = Filesystem::lockFile(fullPath); !result.has_value()) {
		ErrorHandler::ExecutionCompletionErrorType error; // NOLINT(cppcoreguidelines-init-variables)
		switch (result.error()) {
			case Filesystem::FilePermissionModificationError::FileDoesNotExist: {
				error = ErrorHandler::ExecutionCompletionErrorType::ObjectDoesNotExist;
				break;
			}
			case Filesystem::FilePermissionModificationError::PathLeadsToDirectory: {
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
	if (not message.assertTC(ServiceType, UnlockFile)) {
		return;
	}

	auto repositoryPath = message.readOctetString<Filesystem::ObjectPathSize>();
	auto fileName = message.readOctetString<Filesystem::ObjectPathSize>();
	auto fullPath = getFullPath(repositoryPath, fileName);

	if (findWildcardPosition(fullPath)) {
		ErrorHandler::reportError(message, ErrorHandler::ExecutionStartErrorType::UnexpectedWildcard);
		return;
	}

	if (auto result = Filesystem::unlockFile(fullPath); !result.has_value()) {
		ErrorHandler::ExecutionCompletionErrorType error; // NOLINT(cppcoreguidelines-init-variables)
		switch (result.error()) {
			case Filesystem::FilePermissionModificationError::FileDoesNotExist: {
				error = ErrorHandler::ExecutionCompletionErrorType::ObjectDoesNotExist;
				break;
			}
			case Filesystem::FilePermissionModificationError::PathLeadsToDirectory: {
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
	if (not message.assertTC(ServiceType, FindFiles)) {
		return;
	}
	auto repositoryPath = message.readOctetString<Filesystem::ObjectPathSize>();
	const auto searchPattern = message.readOctetString<Filesystem::ObjectPathSize>();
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
			case Filesystem::FileSearchError::DirectoryDoesNotExist:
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

void FileManagementService::foundFilesReport(const ObjectPath& repositoryPath, const ObjectPath& searchPattern, const Filesystem::FoundFiles& foundFiles) {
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
	message.assertTC(ServiceType, CreateDirectory);

	auto repositoryPath = message.readOctetString<Filesystem::ObjectPathSize>();
	auto directoryPath = message.readOctetString<Filesystem::ObjectPathSize>();
	auto fullPath = getFullPath(repositoryPath, directoryPath);

	if (findWildcardPosition(fullPath)) {
		ErrorHandler::reportError(message, ErrorHandler::ExecutionStartErrorType::UnexpectedWildcard);
		return;
	}

	auto repositoryType = Filesystem::getNodeType(repositoryPath);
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
			case Filesystem::DirectoryCreationError::DirectoryAlreadyExists: {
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
	message.assertTC(ServiceType, DeleteDirectory);

	auto repositoryPath = message.readOctetString<Filesystem::ObjectPathSize>();
	auto directoryPath = message.readOctetString<Filesystem::ObjectPathSize>();
	auto fullPath = getFullPath(repositoryPath, directoryPath);

	if (findWildcardPosition(fullPath)) {
		ErrorHandler::reportError(message, ErrorHandler::ExecutionStartErrorType::UnexpectedWildcard);
		return;
	}

	auto repositoryType = Filesystem::getNodeType(repositoryPath);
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
		using Filesystem::DirectoryDeletionError;
		switch (fileDeletionError.value()) {
			case DirectoryDeletionError::DirectoryDoesNotExist:
				ErrorHandler::reportError(message, ErrorHandler::ExecutionCompletionErrorType::ObjectDoesNotExist);
				break;
			case DirectoryDeletionError::DirectoryIsNotEmpty:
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

	auto repositoryPath = message.readOctetString<Filesystem::ObjectPathSize>();
	auto oldDirectoryName = message.readOctetString<Filesystem::ObjectPathSize>();
	auto oldFullPath = getFullPath(repositoryPath, oldDirectoryName);
	auto newDirectoryName = message.readOctetString<Filesystem::ObjectPathSize>();
	auto newFullPath = getFullPath(repositoryPath, newDirectoryName);

	if (findWildcardPosition(oldFullPath) || findWildcardPosition(newFullPath)) {
		ErrorHandler::reportError(message, ErrorHandler::ExecutionStartErrorType::UnexpectedWildcard);
		return;
	}

	auto repositoryType = Filesystem::getNodeType(repositoryPath);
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

	if (auto result = Filesystem::renameDirectory(oldFullPath, newFullPath); !result.has_value()) {
		ErrorHandler::ExecutionCompletionErrorType error; // NOLINT(cppcoreguidelines-init-variables)
		switch (result.error()) {
			case Filesystem::DirectoryRenameError::DirectoryDoesNotExist: {
				error = ErrorHandler::ExecutionCompletionErrorType::ObjectDoesNotExist;
				break;
			}
			case Filesystem::DirectoryRenameError::DirectoryContainsLockedFile: {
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
	if (not message.assertTC(ServiceType, ReportSummaryDirectory)) {
		return;
	}

	auto repositoryPath = message.readOctetString<Filesystem::ObjectPathSize>();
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
			case Filesystem::ReportDirectorySummaryError::DirectoryDoesNotExist: {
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

void FileManagementService::summaryDirectoryReport(const ObjectPath& repositoryPath, const Filesystem::DirectoryContentSummary& summary) {
	Message report = createTM(SummaryDirectoryReport);
	report.appendOctetString(repositoryPath);
	report.appendUint8(static_cast<uint8_t>(summary.notifications.size()));
	for (const auto& notification: summary.notifications) {
		report.appendUint8(static_cast<uint8_t>(notification.nodeType));
		report.appendOctetString(notification.objectName);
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
		default:
			ErrorHandler::reportInternalError(ErrorHandler::OtherMessageType);
	}
}
