#include "ECSS_Configuration.hpp"
#include <ErrorHandler.hpp>
#include <Logger.hpp>
#include <ServicePool.hpp>
#include <etl/error_handler.h>
#include "Services/RequestVerificationService.hpp"

ErrorHandler::ExecutionCompletionErrorType ErrorHandler::mapFileAccessError(Filesystem::Error error,
                                                                            ExecutionCompletionErrorType operationError) {
	switch (error) {
		case Filesystem::Error::FileDoesNotExist:
			return ObjectDoesNotExist;
		case Filesystem::Error::CommunicationFailure:
			return FileSystemCommunicationFailure;
		case Filesystem::Error::InsufficientSpace:
			return FileSystemInsufficientSpace;
		default:
			return operationError;
	}
}

template <>
void ErrorHandler::reportError(const Message& message, AcceptanceErrorType errorCode) {
	reportError(message, errorCode, {});
}

void ErrorHandler::reportError(const Message& message, AcceptanceErrorType errorCode,
                               [[maybe_unused]] const etl::span<const uint8_t>& auxiliaryData) {
#ifdef SERVICE_REQUESTVERIFICATION
	Services.requestVerification.failAcceptanceVerification(message, errorCode, auxiliaryData);
#endif

	logError(message, errorCode);
}

template <>
void ErrorHandler::reportError(const Message& message, ExecutionStartErrorType errorCode) {
#ifdef SERVICE_REQUESTVERIFICATION
	Services.requestVerification.failStartExecutionVerification(message, errorCode);
#endif

	logError(message, errorCode);
}

void ErrorHandler::reportProgressError(const Message& message, ExecutionProgressErrorType errorCode, [[maybe_unused]] StepId stepID) {
#ifdef SERVICE_REQUESTVERIFICATION
	Services.requestVerification.failProgressExecutionVerification(message, errorCode, stepID);
#endif

	logError(message, errorCode);
}

template <>
void ErrorHandler::reportError(const Message& message, ExecutionCompletionErrorType errorCode) {
#ifdef SERVICE_REQUESTVERIFICATION
	Services.requestVerification.failCompletionExecutionVerification(message, errorCode);
#endif

	logError(message, errorCode);
}

template <>
void ErrorHandler::reportError(const Message& message, RoutingErrorType errorCode) {
#ifdef SERVICE_REQUESTVERIFICATION
	Services.requestVerification.failRoutingVerification(message, errorCode);
#endif

	logError(message, errorCode);
}

void ErrorHandler::reportInternalError(ErrorHandler::InternalErrorType errorCode, const char* file, int line) {
	logError(errorCode);

	if (file == nullptr) {
		return;
	}

	const char* suffix = file;
	for (const char* cursor = suffix; *cursor != '\0'; ++cursor) {
		if ((*cursor == '/') || (*cursor == '\\')) {
			suffix = cursor + 1;
		}
	}

	if (suffix[0] != '\0') {
		LOG_ERROR << suffix << ":" << line;
	}
}

void ErrorHandler::logEtlError(const etl::exception& etlError) {
	LOG_ERROR << "ETL Error: " << etlError.what() << " in file: " << etlError.file_name() << " at line: " << etlError.line_number();
}

void ErrorHandler::registerEtlErrorLogger() {
	etl::error_handler::set_callback<logEtlError>();
}
