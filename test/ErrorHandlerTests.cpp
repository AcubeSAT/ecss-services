#include <ErrorHandler.hpp>
#include <algorithm>
#include <catch2/catch_all.hpp>
#include <etl/array.h>
#include <etl/platform.h>
#include <etl/vector.h>
#include "Services/RequestVerificationService.hpp"
#include "Services/ServiceTests.hpp"
#include "macros.hpp"

TEST_CASE("Error: Failed Acceptance", "[errors]") {
	Message failedMessage(38, 32, Message::TC, 47);
	ErrorHandler::reportError(failedMessage, ErrorHandler::MessageTooShort);

	REQUIRE(ServiceTests::hasOneMessage());
	CHECK(ServiceTests::thrownError(ErrorHandler::MessageTooShort));
	Message report = ServiceTests::get(0);

	// Check that a TM[1,2] message was returned
	CHECK(report.serviceType == RequestVerificationService::ServiceType);
	CHECK(report.messageType == RequestVerificationService::MessageType::FailedAcceptanceReport);
	CHECK(report.packetType == Message::TM);
	REQUIRE(report.dataSize == 6);

	CHECK(report.readBits(3) == CCSDSPacketVersion);
	CHECK(report.readBits(1) == static_cast<uint16_t>(Message::TC));
	CHECK(report.readBits(1) == 1);
	CHECK(report.readBits(11) == 47);
	CHECK(report.readBits(2) == ECSSSequenceFlags);
	CHECK(report.readBits(14) == failedMessage.packetSequenceCount);
	CHECK(report.read<ErrorCode>() == ErrorHandler::MessageTooShort);
}

TEST_CASE("Include auxiliary data in a failed acceptance report", "[errors][st01]") {
	const Message failedMessage(38, 32, Message::TC, 47);
	constexpr size_t RequestIdSize = 4;
	constexpr size_t FixedReportSize = RequestIdSize + sizeof(ErrorCode);
	constexpr size_t MaxDataSize = ECSSMaxMessageSize - FixedReportSize;

	const auto DataSize = GENERATE_COPY(size_t{3}, MaxDataSize, MaxDataSize + 1);
	CAPTURE(DataSize);
	etl::array<uint8_t, MaxDataSize + 1> data = {0x80};
	data[DataSize - 1] = 0xff;
	ErrorHandler::reportError(failedMessage, ErrorHandler::MessageTooShort, {data.data(), DataSize});

	REQUIRE(ServiceTests::hasOneMessage());
	CHECK(ServiceTests::thrownError(ErrorHandler::MessageTooShort));
	Message report = ServiceTests::get(0);
	REQUIRE(report.dataSize >= FixedReportSize);
	CHECK(ServiceTests::isVerificationReportOf(report, failedMessage));
	CHECK(report.messageType == RequestVerificationService::MessageType::FailedAcceptanceReport);
	report.skipBytes(RequestIdSize);
	CHECK(report.read<ErrorCode>() == ErrorHandler::MessageTooShort);

	if (DataSize > MaxDataSize) {
		CHECK(ServiceTests::countErrors() == 2);
		CHECK(ServiceTests::thrownError(ErrorHandler::MessageTooLarge));
		CHECK(report.dataSize == FixedReportSize);
	} else {
		CHECK(ServiceTests::countErrors() == 1);
		REQUIRE(report.dataSize == FixedReportSize + DataSize);
		CHECK(std::equal(data.begin(), data.begin() + DataSize, report.data.begin() + FixedReportSize));
	}
}

TEST_CASE("Error: Failed Execution Start", "[errors]") {
	Message failedMessage(38, 32, Message::TC, 56);
	ErrorHandler::reportError(failedMessage, ErrorHandler::UnknownExecutionStartError);

	REQUIRE(ServiceTests::hasOneMessage());
	CHECK(ServiceTests::thrownError(ErrorHandler::UnknownExecutionStartError));
	Message report = ServiceTests::get(0);

	// Check that a TM[1,3] message was returned
	CHECK(report.serviceType == RequestVerificationService::ServiceType);
	CHECK(report.messageType == RequestVerificationService::MessageType::FailedStartOfExecution);
	CHECK(report.packetType == Message::TM);
	REQUIRE(report.dataSize == 6);

	CHECK(report.readBits(3) == CCSDSPacketVersion);
	CHECK(report.readBits(1) == static_cast<uint16_t>(Message::TC));
	CHECK(report.readBits(1) == 1);
	CHECK(report.readBits(11) == 56);
	CHECK(report.readBits(2) == ECSSSequenceFlags);
	CHECK(report.readBits(14) == failedMessage.packetSequenceCount);
	CHECK(report.read<ErrorCode>() == ErrorHandler::UnknownExecutionStartError);
}

TEST_CASE("Error: Failed Execution Progress", "[errors]") {
	Message failedMessage(38, 32, Message::TC, 56);
	ErrorHandler::reportProgressError(failedMessage, ErrorHandler::UnknownExecutionProgressError, 0);

	REQUIRE(ServiceTests::hasOneMessage());
	CHECK(ServiceTests::thrownError(ErrorHandler::UnknownExecutionProgressError));
	Message report = ServiceTests::get(0);

	// Check that a TM[1,6] message was returned
	CHECK(report.serviceType == RequestVerificationService::ServiceType);
	CHECK(report.messageType == RequestVerificationService::MessageType::FailedProgressOfExecution);
	CHECK(report.packetType == Message::TM);
	REQUIRE(report.dataSize == 7);

	CHECK(report.readBits(3) == CCSDSPacketVersion);
	CHECK(report.readBits(1) == static_cast<uint16_t>(Message::TC));
	CHECK(report.readBits(1) == 1);
	CHECK(report.readBits(11) == 56);
	CHECK(report.readBits(2) == ECSSSequenceFlags);
	CHECK(report.readBits(14) == failedMessage.packetSequenceCount);
	CHECK(report.read<ErrorCode>() == ErrorHandler::UnknownExecutionProgressError);
	CHECK(report.read<StepId>() == 0); // stepID
}

TEST_CASE("Error: Failed Execution Completion", "[errors]") {
	Message failedMessage(38, 32, Message::TC, 56);
	ErrorHandler::reportError(failedMessage, ErrorHandler::UnknownExecutionCompletionError);

	REQUIRE(ServiceTests::hasOneMessage());
	CHECK(ServiceTests::thrownError(ErrorHandler::UnknownExecutionCompletionError));
	Message report = ServiceTests::get(0);

	// Check that a TM[1,8] message was returned
	CHECK(report.serviceType == RequestVerificationService::ServiceType);
	CHECK(report.messageType == RequestVerificationService::MessageType::FailedCompletionOfExecution);
	CHECK(report.packetType == Message::TM);
	REQUIRE(report.dataSize == 6);

	CHECK(report.readBits(3) == CCSDSPacketVersion);
	CHECK(report.readBits(1) == static_cast<uint16_t>(Message::TC));
	CHECK(report.readBits(1) == 1);
	CHECK(report.readBits(11) == 56);
	CHECK(report.readBits(2) == ECSSSequenceFlags);
	CHECK(report.readBits(14) == failedMessage.packetSequenceCount);
	CHECK(report.read<ErrorCode>() == ErrorHandler::UnknownExecutionCompletionError);
}

TEST_CASE("Error: Failed Routing", "[errors]") {
	Message failedMessage(38, 32, Message::TC, 71);
	ErrorHandler::reportError(failedMessage, ErrorHandler::UnknownRoutingError);

	REQUIRE(ServiceTests::hasOneMessage());
	CHECK(ServiceTests::thrownError(ErrorHandler::UnknownRoutingError));
	Message report = ServiceTests::get(0);

	// Check that a TM[1,8] message was returned
	CHECK(report.serviceType == RequestVerificationService::ServiceType);
	CHECK(report.messageType == RequestVerificationService::MessageType::FailedRoutingReport);
	CHECK(report.packetType == Message::TM);
	REQUIRE(report.dataSize == 6);

	CHECK(report.readBits(3) == CCSDSPacketVersion);
	CHECK(report.readBits(1) == static_cast<uint16_t>(Message::TC));
	CHECK(report.readBits(1) == 1);
	CHECK(report.readBits(11) == 71);
	CHECK(report.readBits(2) == ECSSSequenceFlags);
	CHECK(report.readBits(14) == failedMessage.packetSequenceCount);
	CHECK(report.read<ErrorCode>() == ErrorHandler::UnknownRoutingError);
}

TEST_CASE("Assertion failure logs an internal error and does not send a TM", "[errors]") {
	REQUIRE_FALSE(ASSERT_INTERNAL(false, ErrorHandler::UnknownInternalError));
	CHECK(ServiceTests::thrownError(ErrorHandler::UnknownInternalError));
	CHECK(ServiceTests::count() == 0);
}

TEST_CASE("Passing assertion does not log or send a TM", "[errors]") {
	REQUIRE(ASSERT_INTERNAL(true, ErrorHandler::UnknownInternalError));
	CHECK(ServiceTests::hasNoErrors());
	CHECK(ServiceTests::count() == 0);
}

TEST_CASE("Internal error logs basename and line", "[errors]") {
	ErrorHandler::reportInternalError(ErrorHandler::UnknownInternalError, "src/Time/UTCTimestamp.cpp", 9);
	CHECK(ServiceTests::thrownError(ErrorHandler::UnknownInternalError));
	CHECK(ServiceTests::lastLog.find("UTCTimestamp.cpp:9") != std::string::npos);
}

TEST_CASE("ETL errors are logged without throwing C++ exceptions", "[errors][etl]") {
	STATIC_REQUIRE(ETL_USING_EXCEPTIONS == 0);

	etl::vector<uint8_t, 1> values;
	values.push_back(1);
	values.push_back(2);

	CHECK(values.size() == 1);
	CHECK(ServiceTests::lastLog.find("ETL Error") != std::string::npos);
	CHECK(ServiceTests::lastLog.find("vector") != std::string::npos);
	CHECK(ServiceTests::count() == 0);
}
