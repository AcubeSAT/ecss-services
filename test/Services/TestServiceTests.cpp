#include <Message.hpp>
#include <Services/TestService.hpp>
#include <catch2/catch_all.hpp>
#include "ServiceTests.hpp"

TestService& testService = Services.testService;

TEST_CASE("TC[17,1] and TM[17,2]", "[service][st17]") {
	constexpr ApplicationProcessUserId SourceId = 5;
	Message request(TestService::ServiceType, TestService::AreYouAliveTest, Message::TC, ApplicationId, SourceId);
	MessageParser::execute(request);

	REQUIRE(ServiceTests::hasOneMessage());
	const auto& response = ServiceTests::get(0);
	CHECK(response.serviceType == TestService::ServiceType);
	CHECK(response.messageType == TestService::AreYouAliveTestReport);
	CHECK(response.applicationId == ApplicationId);
	CHECK(response.destinationId == SourceId);
	CHECK(response.dataSize == 0);
}

TEST_CASE("TC[17,3] without a configured connection test", "[service][st17]") {
	constexpr ApplicationProcessUserId SourceId = 5;
	const ApplicationProcessId target = GENERATE(0, 1, 2, 3, 4, 5, 0x7FF, 0xFFFF);
	Message request(TestService::ServiceType, TestService::OnBoardConnectionTest, Message::TC, ApplicationId, SourceId);
	request.append<ApplicationProcessId>(target);
	MessageParser::execute(request);

	CHECK(ServiceTests::thrownError(ErrorHandler::UnsupportedConnectionTest));
	REQUIRE(ServiceTests::hasOneMessage());
	const auto& response = ServiceTests::get(0);
	CHECK(ServiceTests::isVerificationReportOf(response, request));
	CHECK(response.messageType == RequestVerificationService::FailedStartOfExecution);
	CHECK(response.destinationId == SourceId);
}

TEST_CASE("TM[17,4] for a confirmed connection", "[service][st17]") {
	constexpr ApplicationProcessId TestedId = 3;
	constexpr ApplicationProcessUserId SourceId = 5;
	Message request(TestService::ServiceType, TestService::OnBoardConnectionTest, Message::TC, ApplicationId, SourceId);
	request.append<ApplicationProcessId>(TestedId);
	testService.onBoardConnectionReport(TestedId, request);

	REQUIRE(ServiceTests::hasOneMessage());
	Message response = ServiceTests::get(0);
	CHECK(response.serviceType == TestService::ServiceType);
	CHECK(response.messageType == TestService::OnBoardConnectionTestReport);
	CHECK(response.destinationId == SourceId);
	REQUIRE(response.dataSize == sizeof(ApplicationProcessId));
	CHECK(response.read<ApplicationProcessId>() == TestedId);
}
