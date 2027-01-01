#include "ECSS_Configuration.hpp"
#ifdef SERVICE_TEST

#include "ServicePool.hpp"
#include "Services/TestService.hpp"

bool TestService::prepareAcceptance(const Message& request) {
	if (!accepts(request, false)) {
		return false;
	}
	if (request.messageType == AreYouAliveTest) {
		return Services.reserveMessageTypeCounter(ServiceType, AreYouAliveTestReport, request.sourceId);
	}
	return Services.reserveMessageTypeCounter(RequestVerificationService::ServiceType,
	                                          RequestVerificationService::FailedStartOfExecution, request.sourceId);
}

void TestService::areYouAlive(const Message& request) {
	if (request.assertTC(ServiceType, AreYouAliveTest) && accepts(request, true)) {
		areYouAliveReport(request);
	}
}

void TestService::areYouAliveReport(const Message& request) {
	Message report = createTM(AreYouAliveTestReport, request);
	handleMessage(report);
}

void TestService::onBoardConnection(const Message& request) {
	if (request.assertTC(ServiceType, OnBoardConnectionTest) && accepts(request, true)) {
		ErrorHandler::reportError(request, ErrorHandler::UnsupportedConnectionTest);
	}
}

void TestService::onBoardConnectionReport(ApplicationProcessId testedId, const Message& request) {
	Message report = createTM(OnBoardConnectionTestReport, request);
	report.append<ApplicationProcessId>(testedId);
	handleMessage(report);
}

void TestService::execute(const Message& message) {
	switch (message.messageType) {
		case AreYouAliveTest:
			areYouAlive(message);
			break;
		case OnBoardConnectionTest:
			onBoardConnection(message);
			break;
		default:
			accepts(message, true);
	}
}

bool TestService::accepts(const Message& request, bool reportFailure) {
	if (request.applicationId != ApplicationId || request.packetType != Message::TC || request.serviceType != ServiceType) {
		return false;
	}

	if (request.messageType == AreYouAliveTest && request.dataSize == 0) {
		return true;
	}
	if (request.messageType == OnBoardConnectionTest && request.dataSize == sizeof(ApplicationProcessId)) {
		return true;
	}

	if (reportFailure) {
		const bool MissingId = request.messageType == OnBoardConnectionTest && request.dataSize < sizeof(ApplicationProcessId);
		ErrorHandler::reportError(request, MissingId ? ErrorHandler::MessageTooShort : ErrorHandler::UnacceptableMessage);
	}
	return false;
}

#endif
