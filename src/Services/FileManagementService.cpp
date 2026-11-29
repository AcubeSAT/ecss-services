#include "Services/FileManagementService.hpp"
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

	storeMessage(report);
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
	auto searchPattern = message.readOctetString<Filesystem::ObjectPathSize>();
	const auto fullPath = getFullPath(repositoryPath, searchPattern);

	if (findWildcardPosition(getRepositoryPath(repositoryPath))) {
		ErrorHandler::reportError(message, ErrorHandler::ExecutionStartErrorType::UnexpectedWildcard);
		return;
	}

	if (auto repositoryType = Filesystem::getNodeType(repositoryPath);
		not repositoryType.has_value() || repositoryType.value() != Filesystem::NodeType::Directory) {
		ErrorHandler::reportError(message,ErrorHandler::ExecutionStartErrorType::ObjectPathIsInvalid);
		return;
	}

	if (not validateSearchPattern(searchPattern).has_value()) {
		ErrorHandler::reportError(message, ErrorHandler::ExecutionStartErrorType::InvalidSearchPattern);
		return;
	}

	const auto result = Filesystem::findFiles(fullPath);

	if (result.has_value()) {
		foundFilesReport(repositoryPath, searchPattern, result.value());
	} else {
		constexpr ErrorHandler::ExecutionCompletionErrorType error =
			ErrorHandler::ExecutionCompletionErrorType::UnknownExecutionCompletionError;
		ErrorHandler::reportError(message, error);
	}

}

void FileManagementService::foundFilesReport(const ObjectPath& repositoryPath, const ObjectPath& searchPattern, const Filesystem::FoundFiles& foundFiles) {
	Message report = createTM(FoundFilesReport);
	report.appendOctetString(repositoryPath);
	report.appendOctetString(searchPattern);

	if (foundFiles.isTruncated) {
		ErrorHandler::reportInternalError(ErrorHandler::MessageTooLarge);
	}

	uint8_t numberOfPaths = 0;
	size_t reportSize = report.dataSize + sizeof(numberOfPaths);
	for (const auto& path: foundFiles.paths) {
		reportSize += sizeof(uint16_t) + path.size();
		if (reportSize >= ECSSMaxMessageSize) {
			ErrorHandler::reportInternalError(ErrorHandler::MessageTooLarge);
			break;
		}
		numberOfPaths++;
	}

	report.appendUint8(numberOfPaths);
	for (uint8_t path = 0; path < numberOfPaths; path++) {
		report.appendOctetString(foundFiles.paths[path]);
	}

	storeMessage(report);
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
		default:
			ErrorHandler::reportInternalError(ErrorHandler::OtherMessageType);
	}
}
