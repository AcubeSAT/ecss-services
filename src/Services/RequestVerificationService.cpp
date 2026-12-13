#include "ECSS_Configuration.hpp"
#ifdef SERVICE_REQUESTVERIFICATION

#include "Services/RequestVerificationService.hpp"


void RequestVerificationService::assembleReportMessage(const Message& request, Message& report) {

	report.appendEnumerated(CCSDSPacketVersionBits, CCSDSPacketVersion);
	report.appendEnumerated(PacketTypeBits, request.packetType);
	report.appendBits(SecondaryHeaderFlagBits, SecondaryHeaderFlag);
	report.appendEnumerated(ApplicationIdBits, request.applicationId);
	report.appendEnumerated(ECSSSequenceFlagsBits, ECSSSequenceFlags);
	report.appendBits(PacketSequenceCountBits, request.packetSequenceCount);
}

void RequestVerificationService::successAcceptanceVerification(const Message& request) {
	// TM[1,1] successful acceptance verification report

	Message report = createTM(RequestVerificationService::MessageType::SuccessfulAcceptanceReport, request);

	assembleReportMessage(request, report);
	handleMessage(report);
}

void RequestVerificationService::failAcceptanceVerification(const Message& request,
                                                            ErrorHandler::AcceptanceErrorType errorCode) {
	// TM[1,2] failed acceptance verification report

	Message report = createTM(RequestVerificationService::MessageType::FailedAcceptanceReport, request);

	assembleReportMessage(request, report);
	report.append<ErrorCode>(errorCode); // error code

	handleMessage(report);
}

void RequestVerificationService::successStartExecutionVerification(const Message& request) {
	// TM[1,3] successful start of execution verification report

	Message report = createTM(RequestVerificationService::MessageType::SuccessfulStartOfExecution, request);

	assembleReportMessage(request, report);

	handleMessage(report);
}

void RequestVerificationService::failStartExecutionVerification(const Message& request,
                                                                ErrorHandler::ExecutionStartErrorType errorCode) {
	// TM[1,4] failed start of execution verification report

	Message report = createTM(RequestVerificationService::MessageType::FailedStartOfExecution, request);

	assembleReportMessage(request, report);

	report.append<ErrorCode>(errorCode); // error code

	handleMessage(report);
}

void RequestVerificationService::successProgressExecutionVerification(const Message& request, StepId stepID) {
	// TM[1,5] successful progress of execution verification report

	Message report = createTM(RequestVerificationService::MessageType::SuccessfulProgressOfExecution, request);

	assembleReportMessage(request, report);
	report.append<StepId>(stepID); // step ID

	handleMessage(report);
}

void RequestVerificationService::failProgressExecutionVerification(const Message& request,
                                                                   ErrorHandler::ExecutionProgressErrorType errorCode,
                                                                   StepId stepID) {
	// TM[1,6] failed progress of execution verification report

	Message report = createTM(RequestVerificationService::MessageType::FailedProgressOfExecution, request);

	assembleReportMessage(request, report);
	report.append<StepId>(stepID);      // step ID
	report.append<ErrorCode>(errorCode); // error code

	handleMessage(report);
}

void RequestVerificationService::successCompletionExecutionVerification(const Message& request) {
	// TM[1,7] successful completion of execution verification report

	Message report = createTM(RequestVerificationService::MessageType::SuccessfulCompletionOfExecution, request);

	assembleReportMessage(request, report);

	handleMessage(report);
}

void RequestVerificationService::failCompletionExecutionVerification(
    const Message& request, ErrorHandler::ExecutionCompletionErrorType errorCode) {
	// TM[1,8] failed completion of execution verification report

	Message report = createTM(RequestVerificationService::MessageType::FailedCompletionOfExecution, request);

	assembleReportMessage(request, report);
	report.append<ErrorCode>(errorCode); // error code

	handleMessage(report);
}

void RequestVerificationService::failRoutingVerification(const Message& request,
                                                         ErrorHandler::RoutingErrorType errorCode) {
	// TM[1,10] failed routing verification report

	Message report = createTM(RequestVerificationService::MessageType::FailedRoutingReport, request);

	assembleReportMessage(request, report);
	report.append<ErrorCode>(errorCode); // error code

	handleMessage(report);
}

#endif
