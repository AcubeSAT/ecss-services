#include <ServicePool.hpp>
#include <catch2/catch_all.hpp>
#include "Helpers/AllReportTypes.hpp"
#include "Services/ServiceTests.hpp"

TEST_CASE("Reset the whole service pool and restart both telemetry counters", "[service]") {
	const Message Request(TestService::ServiceType, TestService::AreYouAliveTest, Message::TC);
	Services.eventAction.setEventActionFunctionStatus(false);
	Services.eventReport.disableAllEvents();
	Services.testService.areYouAlive(Request);
	REQUIRE(ServiceTests::hasOneMessage());

	Services.reset();

	CHECK(Services.eventAction.getEventActionFunctionStatus());
	CHECK(Services.eventReport.getStateOfEvents()[EventReportService::MCUStart]);
	Services.testService.areYouAlive(Request);
	REQUIRE(ServiceTests::count() == 2);
	CHECK(ServiceTests::get(1).messageTypeCounter == 0);
	CHECK(ServiceTests::get(1).packetSequenceCount == 0);
}

TEST_CASE("Restore default report forwarding on each ST[14] reset", "[service][st14]") {
	const Message Request(TestService::ServiceType, TestService::AreYouAliveTest, Message::TC);
	Services.eventReport.disableAllEvents();
	for (size_t i = 0; i < 2; ++i) {
		Services.realTimeForwarding.applicationProcessConfiguration.definitions.clear();
		Services.testService.areYouAlive(Request);
		REQUIRE(ServiceTests::count() == i);

		Services.resetService(&ServicePool::realTimeForwarding);

		Services.testService.areYouAlive(Request);
		REQUIRE(ServiceTests::count() == i + 1);
		CHECK(ServiceTests::get(i).serviceType == TestService::ServiceType);
		CHECK(ServiceTests::get(i).messageType == TestService::MessageType::AreYouAliveTestReport);
		CHECK(Services.eventReport.getStateOfEvents().none());
	}
}

TEST_CASE("Ignore a null service member pointer", "[service]") {
	Services.eventAction.setEventActionFunctionStatus(false);

	Services.resetService<EventActionService>(nullptr);

	CHECK_FALSE(Services.eventAction.getEventActionFunctionStatus());
}

TEST_CASE("Keep the last counter for the ST[17] result and preserve event reports", "[service][st17]") {
	const auto type = GENERATE(TestService::AreYouAliveTest, TestService::OnBoardConnectionTest);
	Services.reset();
	size_t remainingCounters = ECSSTotalMessageTypes;
	for (const auto& service: AllReportTypes::MessagesOfService) {
		REQUIRE(remainingCounters > service.reportTypes.size());
		remainingCounters -= service.reportTypes.size();
	}
	for (ApplicationProcessUserId source = 1; source < remainingCounters; ++source) {
		REQUIRE(Services.getAndUpdateMessageTypeCounter(TestService::ServiceType, TestService::AreYouAliveTestReport, source).has_value());
	}

	constexpr ApplicationProcessUserId SourceId = 0x1234;
	Message request(TestService::ServiceType, type, Message::TC, ApplicationId, SourceId);
	request.acknowledgementFlags = Message::AcknowledgeAcceptance;
	if (type == TestService::OnBoardConnectionTest) {
		request.append<ApplicationProcessId>(3);
	}

	for (uint16_t attempt = 0; attempt < 2; ++attempt) {
		Services.requestVerification.successAcceptanceVerification(request);
		MessageParser::execute(request);

		CAPTURE(static_cast<uint16_t>(type), attempt);
		CHECK(ServiceTests::thrownError(ErrorHandler::MapFull));
		REQUIRE(ServiceTests::hasOneMessage());
		const auto& result = ServiceTests::get(0);
		CHECK(result.destinationId == SourceId);
		CHECK(result.messageTypeCounter == attempt);
		CHECK(result.packetSequenceCount == attempt);
		if (type == TestService::AreYouAliveTest) {
			CHECK(result.serviceType == TestService::ServiceType);
			CHECK(result.messageType == TestService::AreYouAliveTestReport);
		} else {
			CHECK(ServiceTests::thrownError(ErrorHandler::UnsupportedConnectionTest));
			CHECK(ServiceTests::isVerificationReportOf(result, request));
			CHECK(result.messageType == RequestVerificationService::FailedStartOfExecution);
		}
		ServiceTests::resetErrors();
	}

	Services.eventReport.highSeverityAnomalyReport(EventReportService::UnknownEvent, "");
	REQUIRE(ServiceTests::hasOneMessage());
	const auto& report = ServiceTests::get(0);
	CHECK(report.serviceType == EventReportService::ServiceType);
	CHECK(report.messageType == EventReportService::HighSeverityAnomalyReport);
	CHECK(report.messageTypeCounter == 0);
	CHECK(report.destinationId == 0);
}
