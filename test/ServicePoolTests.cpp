#include <ServicePool.hpp>
#include <catch2/catch_all.hpp>
#include "Services/ServiceTests.hpp"

TEST_CASE("Reset the whole service pool and restart both telemetry counters", "[service]") {
	Services.eventAction.setEventActionFunctionStatus(false);
	Services.eventReport.disableAllEvents();
	Services.testService.areYouAliveReport();
	REQUIRE(ServiceTests::hasOneMessage());

	Services.reset();

	CHECK(Services.eventAction.getEventActionFunctionStatus());
	CHECK(Services.eventReport.getStateOfEvents()[EventReportService::MCUStart]);
	Services.testService.areYouAliveReport();
	REQUIRE(ServiceTests::count() == 2);
	CHECK(ServiceTests::get(1).messageTypeCounter == 0);
	CHECK(ServiceTests::get(1).packetSequenceCount == 0);
}

TEST_CASE("Restore default report forwarding on each ST[14] reset", "[service][st14]") {
	Services.eventReport.disableAllEvents();
	for (size_t i = 0; i < 2; ++i) {
		Services.realTimeForwarding.applicationProcessConfiguration.definitions.clear();
		Services.testService.areYouAliveReport();
		REQUIRE(ServiceTests::count() == i);

		Services.resetService(&ServicePool::realTimeForwarding);

		Services.testService.areYouAliveReport();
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
