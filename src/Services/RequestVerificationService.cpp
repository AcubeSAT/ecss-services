#include "ECSS_Configuration.hpp"
#ifdef SERVICE_REQUESTVERIFICATION

#include "Services/RequestVerificationService.hpp"
#ifdef SERVICE_TEST
#include "Services/TestService.hpp"
#endif

void RequestVerificationService::assembleReportMessage(const Message& request, Message& report) {
#ifdef SERVICE_TEST
	if (request.serviceType == TestService::ServiceType) {
		report.destinationId = request.sourceId;
	}
#endif
	report.appendEnumerated(CCSDSPacketVersionBits, CCSDSPacketVersion);
	report.appendEnumerated(PacketTypeBits, request.packetType);
	report.appendBits(SecondaryHeaderFlagBits, SecondaryHeaderFlag);
	report.appendEnumerated(ApplicationIdBits, request.applicationId);
	report.appendEnumerated(ECSSSequenceFlagsBits, ECSSSequenceFlags);
	report.appendBits(PacketSequenceCountBits, request.packetSequenceCount);
}

void RequestVerificationService::successAcceptanceVerification(const Message& request) {
	if (not request.hasAcknowledgementFlag(Message::AcknowledgeAcceptance)) {
		return;
	}
#ifdef SERVICE_TEST
	if (request.serviceType == TestService::ServiceType && !TestService::prepareAcceptance(request)) {
		return;
	}
#endif

	Message report = createTM(RequestVerificationService::MessageType::SuccessfulAcceptanceReport);

	assembleReportMessage(request, report);
	handleMessage(report);
}

void RequestVerificationService::failAcceptanceVerification(const Message& request,
                                                            ErrorHandler::AcceptanceErrorType errorCode,
                                                            const etl::span<const uint8_t>& auxiliaryData) {
	Message report = createTM(RequestVerificationService::MessageType::FailedAcceptanceReport);

	assembleReportMessage(request, report);
	report.append<ErrorCode>(errorCode);
	if (ASSERT_INTERNAL(auxiliaryData.size() <= report.data.size() - report.dataSize, ErrorHandler::MessageTooLarge)) {
		for (const uint8_t byte: auxiliaryData) {
			report.appendByte(byte);
		}
	}

	handleMessage(report);
}

void RequestVerificationService::successStartExecutionVerification(const Message& request) {
	if (not request.hasAcknowledgementFlag(Message::AcknowledgeStart)) {
		return;
	}

	Message report = createTM(RequestVerificationService::MessageType::SuccessfulStartOfExecution);

	assembleReportMessage(request, report);

	handleMessage(report);
}

void RequestVerificationService::failStartExecutionVerification(const Message& request,
                                                                ErrorHandler::ExecutionStartErrorType errorCode) {
	Message report = createTM(RequestVerificationService::MessageType::FailedStartOfExecution);

	assembleReportMessage(request, report);

	report.append<ErrorCode>(errorCode);

	handleMessage(report);
}

void RequestVerificationService::successProgressExecutionVerification(const Message& request, StepId stepID) {
	if (not request.hasAcknowledgementFlag(Message::AcknowledgeProgress)) {
		return;
	}

	Message report = createTM(RequestVerificationService::MessageType::SuccessfulProgressOfExecution);

	assembleReportMessage(request, report);
	report.append<StepId>(stepID);

	handleMessage(report);
}

void RequestVerificationService::failProgressExecutionVerification(const Message& request,
                                                                   ErrorHandler::ExecutionProgressErrorType errorCode,
                                                                   StepId stepID) {
	Message report = createTM(RequestVerificationService::MessageType::FailedProgressOfExecution);

	assembleReportMessage(request, report);
	report.append<StepId>(stepID);
	report.append<ErrorCode>(errorCode);

	handleMessage(report);
}

void RequestVerificationService::successCompletionExecutionVerification(const Message& request) {
	if (not request.hasAcknowledgementFlag(Message::AcknowledgeCompletion)) {
		return;
	}

	Message report = createTM(RequestVerificationService::MessageType::SuccessfulCompletionOfExecution);

	assembleReportMessage(request, report);

	handleMessage(report);
}

void RequestVerificationService::failCompletionExecutionVerification(
    const Message& request, ErrorHandler::ExecutionCompletionErrorType errorCode) {
	Message report = createTM(RequestVerificationService::MessageType::FailedCompletionOfExecution);

	assembleReportMessage(request, report);
	report.append<ErrorCode>(errorCode);

	handleMessage(report);
}

void RequestVerificationService::failRoutingVerification(const Message& request,
                                                         ErrorHandler::RoutingErrorType errorCode) {
	Message report = createTM(RequestVerificationService::MessageType::FailedRoutingReport);

	assembleReportMessage(request, report);
	report.append<ErrorCode>(errorCode);

	handleMessage(report);
}

#endif
