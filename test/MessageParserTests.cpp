#include <Message.hpp>
#include <catch2/catch_all.hpp>
#include <cstring>
#include <limits>
#include <vector>
#include "Helpers/CRCHelper.hpp"
#include "Helpers/TimeGetter.hpp"
#include "MessageParser.hpp"
#include "Services/ServiceTests.hpp"

/**
 * Returns the bytes of @p string as a span
 */
static etl::span<const uint8_t> viewBytes(const etl::istring& string) {
	return {reinterpret_cast<const uint8_t*>(string.data()), string.size()};
}

TEST_CASE("TC message parsing", "[MessageParser]") {
	const char expectedData[] = "hello";

	if constexpr (ECSSCRCIncluded) {
        uint8_t packet[] = {0x18, 0x07, 0xe0, 0x07, 0x00, 0x0b, 0x20, 0x81, 0x1f, 0x00, 0x00, 0x68, 0x65, 0x6c, 0x6c, 0x6f, 0x9b, 0xe8};
        Message message = MessageParser::parse(packet);

		CHECK(message.packetType == Message::TC);
		CHECK(message.applicationId == 7);
		CHECK(message.packetSequenceCount == 8199);
		CHECK(message.dataSize == 5);
		CHECK(message.serviceType == 129);
		CHECK(message.messageType == 31);
		CHECK(message.sourceId == 0);
		CHECK(memcmp(message.data.begin(), expectedData, message.dataSize) == 0);
    } else {
        uint8_t packet[] = {0x18, 0x07, 0xe0, 0x07, 0x00, 0x09, 0x20, 0x81, 0x1f, 0x00, 0x00, 0x68, 0x65, 0x6c, 0x6c, 0x6f};
        Message message = MessageParser::parse(packet);

		CHECK(message.packetType == Message::TC);
		CHECK(message.applicationId == 7);
		CHECK(message.packetSequenceCount == 8199);
		CHECK(message.dataSize == std::strlen(expectedData));
		CHECK(message.serviceType == 129);
		CHECK(message.messageType == 31);
		CHECK(message.sourceId == 0);
		CHECK(memcmp(message.data.begin(), expectedData, message.dataSize) == 0);
    }
}

TEST_CASE("TC Message parsing into a string", "[MessageParser]") {
	Message message;
	message.packetType = Message::TC;
	message.applicationId = 7;
	message.serviceType = 129;
	message.messageType = 31;
	message.packetSequenceCount = 8199;
	message.sourceId = 0;
	String<5> sourceString = "hello";
	message.appendString(sourceString);

	CHECK(message.dataSize == sourceString.size());

	String<CCSDSMaxMessageSize> createdPacket = MessageParser::compose(message);
	if constexpr (ECSSCRCIncluded) {
		uint8_t wantedPacket[] = {0x18, 0x07, 0xe0, 0x07, 0x00, 0x0b, 0x20, 0x81, 0x1f, 0x00, 0x00, 0x68, 0x65, 0x6c, 0x6c, 0x6f};

		CHECK(createdPacket.size() == sizeof(wantedPacket) + CRCHelper::CRCField);
		CHECK(memcmp(createdPacket.data(), wantedPacket, sizeof(wantedPacket)) == 0);
		CHECK(CRCHelper::validateCRC(reinterpret_cast<uint8_t*>(createdPacket.data()), createdPacket.size()));
	} else {
		uint8_t wantedPacket[] = {0x18, 0x07, 0xe0, 0x07, 0x00, 0x09, 0x20, 0x81, 0x1f, 0x00, 0x00, 0x68, 0x65, 0x6c, 0x6c, 0x6f};

		CHECK(createdPacket.size() == sizeof(wantedPacket));
		CHECK(memcmp(createdPacket.data(), wantedPacket, sizeof(wantedPacket)) == 0);
	}
}

TEST_CASE("TC parsing from its secondary header and data", "[MessageParser]") {
	constexpr ApplicationProcessUserId SourceId = 7;
	const String<ECSSTCRequestStringSize> RequestData("hello");
	Message request(TestService::ServiceType, TestService::MessageType::AreYouAliveTest, Message::TC, ApplicationId, SourceId);
	request.appendString(RequestData);
	const String<CCSDSMaxMessageSize> ECSSRequest = MessageParser::composeECSS(request, ECSSTCRequestStringSize);

	const Message ParsedRequest = MessageParser::parseECSSTC(viewBytes(ECSSRequest));

	CHECK(ParsedRequest.packetType == Message::TC);
	CHECK(ParsedRequest.serviceType == TestService::ServiceType);
	CHECK(ParsedRequest.messageType == TestService::MessageType::AreYouAliveTest);
	CHECK(ParsedRequest.sourceId == SourceId);
	CHECK(ParsedRequest.dataSize == ECSSTCRequestStringSize - ECSSSecondaryTCHeaderSize);
	CHECK(memcmp(ParsedRequest.data.begin(), RequestData.data(), RequestData.size()) == 0);

	const String<CCSDSMaxMessageSize> UnpaddedRequest = MessageParser::composeECSS(request);
	CHECK(MessageParser::parseECSSTC(viewBytes(UnpaddedRequest)).dataSize == RequestData.size());
}

static void receiveTestRequest(const Message& request) {
	const auto Packet = MessageParser::compose(request);
	Message parsedRequest = MessageParser::parse(viewBytes(Packet));
	REQUIRE(parsedRequest == request);
	Services.requestVerification.successAcceptanceVerification(parsedRequest);
	MessageParser::execute(parsedRequest);
}

TEST_CASE("Acknowledge and execute ST[17] requests only at the destination APID", "[MessageParser][st17]") {
	constexpr ApplicationProcessId OtherApplicationId = 0x401;
	constexpr ApplicationProcessUserId SourceId = std::numeric_limits<ApplicationProcessUserId>::max();
	const auto type = GENERATE(TestService::AreYouAliveTest, TestService::OnBoardConnectionTest);
	const auto destination = GENERATE_COPY(ApplicationId, OtherApplicationId);
	Message request(TestService::ServiceType, type, Message::TC, destination, SourceId);
	request.acknowledgementFlags = Message::AcknowledgeAcceptance;
	if (type == TestService::OnBoardConnectionTest) {
		request.append<ApplicationProcessId>(3);
	}
	receiveTestRequest(request);

	if (destination != ApplicationId) {
		CHECK(ServiceTests::count() == 0);
		return;
	}

	REQUIRE(ServiceTests::count() == 2);
	const auto& acceptance = ServiceTests::get(0);
	CHECK(ServiceTests::isVerificationReportOf(acceptance, request));
	CHECK(acceptance.messageType == RequestVerificationService::SuccessfulAcceptanceReport);
	CHECK(acceptance.destinationId == SourceId);

	const auto ReportPacket = MessageParser::compose(ServiceTests::get(1));
	const Message Report = MessageParser::parse(viewBytes(ReportPacket));
	CHECK(Report.applicationId == ApplicationId);
	CHECK(Report.destinationId == SourceId);
	if (type == TestService::AreYouAliveTest) {
		CHECK(Report.serviceType == TestService::ServiceType);
		CHECK(Report.messageType == TestService::AreYouAliveTestReport);
		CHECK(Report.dataSize == 0);
	} else {
		CHECK(ServiceTests::thrownError(ErrorHandler::UnsupportedConnectionTest));
		CHECK(ServiceTests::isVerificationReportOf(Report, request));
		CHECK(Report.messageType == RequestVerificationService::FailedStartOfExecution);
	}
}

TEST_CASE("Reject malformed ST[17] requests without acknowledging acceptance", "[MessageParser][st17]") {
	constexpr ApplicationProcessUserId SourceId = 0x1234;
	const auto type = GENERATE(TestService::AreYouAliveTest, TestService::OnBoardConnectionTest);
	Message request(TestService::ServiceType, type, Message::TC, ApplicationId, SourceId);
	request.acknowledgementFlags = GENERATE(0, 1);
	request.dataSize = type == TestService::AreYouAliveTest ? 1 : GENERATE(0, 1, 3);
	receiveTestRequest(request);

	const bool MissingId = type == TestService::OnBoardConnectionTest && request.dataSize < sizeof(ApplicationProcessId);
	CHECK(ServiceTests::thrownError(MissingId ? ErrorHandler::MessageTooShort : ErrorHandler::UnacceptableMessage));
	REQUIRE(ServiceTests::hasOneMessage());
	const auto& report = ServiceTests::get(0);
	CHECK(ServiceTests::isVerificationReportOf(report, request));
	CHECK(report.messageType == RequestVerificationService::FailedAcceptanceReport);
	CHECK(report.destinationId == SourceId);
}

TEST_CASE("Reject unknown ST[17] requests only at the destination APID", "[MessageParser][st17]") {
	constexpr ApplicationProcessUserId SourceId = 5;
	constexpr MessageTypeNum UnknownRequest = 5;
	constexpr ApplicationProcessId OtherApplicationId = 3;
	const auto destination = GENERATE_COPY(ApplicationId, OtherApplicationId);
	Message request(TestService::ServiceType, UnknownRequest, Message::TC, destination, SourceId);
	request.acknowledgementFlags = Message::AcknowledgeAcceptance;
	receiveTestRequest(request);

	if (destination != ApplicationId) {
		CHECK(ServiceTests::count() == 0);
		CHECK(ServiceTests::hasNoErrors());
		return;
	}

	CHECK(ServiceTests::thrownError(ErrorHandler::UnacceptableMessage));
	REQUIRE(ServiceTests::hasOneMessage());
	const auto& report = ServiceTests::get(0);
	CHECK(ServiceTests::isVerificationReportOf(report, request));
	CHECK(report.messageType == RequestVerificationService::FailedAcceptanceReport);
	CHECK(report.destinationId == SourceId);
}

TEST_CASE("Send an idle packet without advancing the telemetry sequence count", "[MessageParser]") {
	const Message Request(TestService::ServiceType, TestService::AreYouAliveTest, Message::TC);
	constexpr uint8_t Expected[] = {0x07, 0xFF, 0xC0, 0x00, 0x00, 0x00, 0x00};

	Services.testService.sendIdlePacket();
	REQUIRE(ServiceTests::hasOneMessage());
	const auto Packet = MessageParser::compose(ServiceTests::get(0));
	REQUIRE(Packet.size() == sizeof(Expected));
	CHECK(memcmp(Packet.data(), Expected, sizeof(Expected)) == 0);
	CHECK(MessageParser::parse(viewBytes(Packet)) == ServiceTests::get(0));

	Services.testService.areYouAlive(Request);
	REQUIRE(ServiceTests::count() == 2);
	CHECK(ServiceTests::get(1).packetSequenceCount == 0);
}

TEST_CASE("Ignore idle packets without decoding the idle data", "[MessageParser]") {
	constexpr uint8_t Packet[] = {0x07, 0xFF, 0xC0, 0x01, 0x00, 0x02, 0xAA, 0x55, 0xAA};

	Message message = MessageParser::parse(Packet);
	CHECK(message.applicationId == Message::IdleApplicationId);
	CHECK(message.packetSequenceCount == 1);
	CHECK(message.dataSize == 0);
	MessageParser::execute(message);
	CHECK(ServiceTests::count() == 0);
	CHECK(ServiceTests::hasNoErrors());
}

TEST_CASE("Check the primary header before accepting an idle packet", "[MessageParser]") {
	uint8_t packet[] = {0x07, 0xFF, 0xC0, 0x00, 0x00, 0x00, 0x00};

	SECTION("Secondary header flag set") {
		packet[0] = 0x0F;
	}

	SECTION("Telecommand with the idle APID") {
		packet[0] = 0x17;
	}

	SECTION("Packet shorter than the declared length") {
		packet[5] = 0x01;
	}

	SECTION("Invalid sequence flags") {
		packet[2] = 0x00;
	}

	SECTION("Non-idle APID without a secondary header") {
		packet[1] = 0xFE;
	}

	CHECK(MessageParser::parse(packet) == Message());
	CHECK(ServiceTests::thrownError(ErrorHandler::UnacceptablePacket));
	CHECK(ServiceTests::count() == 0);
}

TEST_CASE("Reject a telecommand addressed to the idle APID", "[MessageParser]") {
	const Message Request(TestService::ServiceType, TestService::MessageType::AreYouAliveTest, Message::TC, Message::IdleApplicationId);

	CHECK(MessageParser::compose(Request).empty());
	CHECK(ServiceTests::thrownError(ErrorHandler::UnacceptablePacket));
}

TEST_CASE("TM message parsing", "[MessageParser]") {
	const char expectedData[] = "hellohi";

	if constexpr (ECSSCRCIncluded) {
		uint8_t packet[] = {0x08, 0x02, 0xc0, 0x4d, 0x00, 0x13, 0x20, 0x16,
	                    	0x11, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	                    	0x00, 0x68, 0x65, 0x6c, 0x6c, 0x6f, 0x68, 0x69};
		
		Time::DefaultCUC time(TimeGetter::getCurrentTimeDefaultCUC());
		packet[13] = (time.formatAsBytes() >> 24) & 0xFF;
		packet[14] = (time.formatAsBytes() >> 16) & 0xFF;
		packet[15] = (time.formatAsBytes() >> 8) & 0xFF;
		packet[16] = (time.formatAsBytes()) & 0xFF;

		uint16_t crc = CRCHelper::calculateCRC(packet, sizeof(packet));
		uint8_t packetCRC[sizeof(packet) + CRCHelper::CRCField];
		std::memcpy(packetCRC, packet, sizeof(packet));
		packetCRC[24] = static_cast<uint8_t>(crc >> 8);
		packetCRC[25] = static_cast<uint8_t>(crc & 0xFF);
		Message message = MessageParser::parse(packetCRC);

		CHECK(message.packetType == Message::TM);
		CHECK(message.applicationId == 2);
		CHECK(message.packetSequenceCount == 77);
		CHECK(message.dataSize == std::strlen(expectedData));
		CHECK(message.serviceType == 22);
		CHECK(message.messageType == 17);
		CHECK(message.timeReferenceStatus == 0);
		CHECK(message.destinationId == 0);
		CHECK(memcmp(message.data.begin(), expectedData, message.dataSize) == 0);

		// Add ECSS and CCSDS header
		String<CCSDSMaxMessageSize> createdPacket = MessageParser::compose(message);
		Time::DefaultCUC messageTime((createdPacket[16] & 0xFF) | ((createdPacket[15] & 0xFF) << 8) | ((createdPacket[14] & 0xFF) << 16) | ((createdPacket[13] & 0xFF) << 24));
		CHECK(messageTime.asTAIseconds() == time.formatAsBytes());
	} else {
		uint8_t packet[] = {0x08, 0x02, 0xc0, 0x4d, 0x00, 0x11, 0x20, 0x16,
	                    	0x11, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	                    	0x00, 0x68, 0x65, 0x6c, 0x6c, 0x6f, 0x68, 0x69};

		Time::DefaultCUC time(TimeGetter::getCurrentTimeDefaultCUC());
		packet[13] = (time.formatAsBytes() >> 24) & 0xFF;
		packet[14] = (time.formatAsBytes() >> 16) & 0xFF;
		packet[15] = (time.formatAsBytes() >> 8) & 0xFF;
		packet[16] = (time.formatAsBytes()) & 0xFF;

		Message message = MessageParser::parse(packet);

		CHECK(message.packetType == Message::TM);
		CHECK(message.applicationId == 2);
		CHECK(message.packetSequenceCount == 77);
		CHECK(message.dataSize == 7);
		CHECK(message.serviceType == 22);
		CHECK(message.messageType == 17);
		CHECK(message.timeReferenceStatus == 0);
		CHECK(message.destinationId == 0);
		CHECK(memcmp(message.data.begin(), expectedData, message.dataSize) == 0);

		// Add ECSS and CCSDS header
		String<CCSDSMaxMessageSize> createdPacket = MessageParser::compose(message);
		Time::DefaultCUC messageTime((createdPacket[16] & 0xFF) | ((createdPacket[15] & 0xFF) << 8) | ((createdPacket[14] & 0xFF) << 16) | ((createdPacket[13] & 0xFF) << 24));
		CHECK(messageTime.asTAIseconds() == time.formatAsBytes());
	}
}

TEST_CASE("TM Message parsing into a string", "[MessageParser]") {
	Message message;
	message.packetType = Message::TM;
	message.applicationId = 2;
	message.packetSequenceCount = 77;
	message.serviceType = 22;
	message.messageType = 17;
	message.destinationId = 0;
	String<7> sourceString = "hellohi";
	message.appendString(sourceString);

	Time::DefaultCUC time(TimeGetter::getCurrentTimeDefaultCUC());
	message.timeTag = time;

	CHECK(message.dataSize == sourceString.size());

	String<CCSDSMaxMessageSize> createdPacket = MessageParser::compose(message);

	if constexpr (ECSSCRCIncluded) {
		uint8_t wantedPacket[] = {0x08, 0x02, 0xc0, 0x4d, 0x00, 0x13, 0x20, 0x16,
	                        	0x11, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	                        	0x00, 0x68, 0x65, 0x6c, 0x6c, 0x6f, 0x68, 0x69};

		wantedPacket[13] = (time.formatAsBytes() >> 24) & 0xFF;
		wantedPacket[14] = (time.formatAsBytes() >> 16) & 0xFF;
		wantedPacket[15] = (time.formatAsBytes() >> 8) & 0xFF;
		wantedPacket[16] = (time.formatAsBytes()) & 0xFF;

		CHECK(createdPacket.size() == sizeof(wantedPacket) + CRCHelper::CRCField);
		CHECK(memcmp(createdPacket.data(), wantedPacket, sizeof(wantedPacket)) == 0);
		CHECK(CRCHelper::validateCRC(reinterpret_cast<uint8_t*>(createdPacket.data()), createdPacket.size()));
	} else {
		uint8_t wantedPacket[] = {0x08, 0x02, 0xc0, 0x4d, 0x00, 0x11, 0x20, 0x16,
	                        	0x11, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	                        	0x00, 0x68, 0x65, 0x6c, 0x6c, 0x6f, 0x68, 0x69};

		wantedPacket[13] = (time.formatAsBytes() >> 24) & 0xFF;
		wantedPacket[14] = (time.formatAsBytes() >> 16) & 0xFF;
		wantedPacket[15] = (time.formatAsBytes() >> 8) & 0xFF;
		wantedPacket[16] = (time.formatAsBytes()) & 0xFF;

		CHECK(createdPacket.size() == sizeof(wantedPacket));
		CHECK(memcmp(createdPacket.data(), wantedPacket, sizeof(wantedPacket)) == 0);
	}
}

TEST_CASE("TM time field holds the time tag of the report", "[MessageParser]") {
	constexpr auto CompositionDelay = std::chrono::seconds(10);
	Message message(TestService::ServiceType, TestService::MessageType::AreYouAliveTestReport, Message::TM,
	                ApplicationId);
	message.finalize();
	const Time::DefaultCUC GenerationTime = TimeGetter::getCurrentTimeDefaultCUC();
	CHECK(message.timeTag == GenerationTime);

	UTCTimestamp compositionTime = ServiceTests::getMockTime();
	compositionTime += CompositionDelay;
	ServiceTests::setMockTime(compositionTime);
	String<CCSDSMaxMessageSize> createdPacket = MessageParser::compose(message);
	const Message ParsedMessage = MessageParser::parse(viewBytes(createdPacket));

	CHECK(ParsedMessage.timeTag == GenerationTime);
	CHECK(ParsedMessage.timeTag != TimeGetter::getCurrentTimeDefaultCUC());

	ServiceTests::reset();
}

TEST_CASE("TM compose and parse consistency", "[MessageParser]") {
	Message message;
	message.packetType = Message::TM;
	message.applicationId = GENERATE(15, 2046);
	message.packetSequenceCount = 8199;
	message.serviceType = 129;
	message.messageType = 31;
	message.messageTypeCounter = 42;
	message.destinationId = 0;
	
	String<10> sourceString = "helloworld";
	message.appendString(sourceString);

	CHECK(message.dataSize == sourceString.size());

	String<CCSDSMaxMessageSize> createdPacket1 = MessageParser::compose(message);
	Message parsedMessage1 = MessageParser::parse(viewBytes(createdPacket1));

	String<CCSDSMaxMessageSize> createdPacket2 = MessageParser::compose(parsedMessage1);
	Message parsedMessage2 = MessageParser::parse(viewBytes(createdPacket2));

	CHECK(createdPacket1 == createdPacket2);
	CHECK(parsedMessage2.packetType == message.packetType);
	CHECK(parsedMessage2.applicationId == message.applicationId);
	CHECK(parsedMessage2.packetSequenceCount == message.packetSequenceCount);
	CHECK(parsedMessage2.serviceType == message.serviceType);
	CHECK(parsedMessage2.messageType == message.messageType);
	CHECK(parsedMessage2.messageTypeCounter == message.messageTypeCounter);
	CHECK(parsedMessage2.timeReferenceStatus == message.timeReferenceStatus);
	CHECK(parsedMessage2.destinationId == message.destinationId);
	CHECK(parsedMessage2.dataSize == message.dataSize);
	CHECK(memcmp(parsedMessage2.data.begin(), message.data.begin(), message.dataSize) == 0);
}

TEST_CASE("TM spacecraft time reference status round trip", "[MessageParser]") {
	Message message;
	message.packetType = Message::TM;
	message.applicationId = 2;
	message.packetSequenceCount = 77;
	message.serviceType = 22;
	message.messageType = 17;
	message.messageTypeCounter = 11;
	message.destinationId = 0;
	message.timeReferenceStatus = 0xFFU;
	String<27> sourceString = "Time Reference Status Test";
	message.appendString(sourceString);

	String<CCSDSMaxMessageSize> createdPacket = MessageParser::compose(message);
	CHECK(static_cast<uint8_t>(createdPacket[6]) == 0x2FU);

	Message parsedMessage = MessageParser::parse(viewBytes(createdPacket));
	CHECK(parsedMessage.timeReferenceStatus == 0x0FU);
	CHECK(parsedMessage.messageTypeCounter == 11);
	CHECK(memcmp(parsedMessage.data.begin(), message.data.begin(), message.dataSize) == 0);

	Message messageWithDifferentStatus = message;
	messageWithDifferentStatus.timeReferenceStatus = 0x0EU;
	CHECK_FALSE(message == messageWithDifferentStatus);
}

TEST_CASE("TC acknowledgement flags round trip", "[MessageParser]") {
	constexpr ApplicationProcessUserId SourceId = 5;
	constexpr SequenceCount PacketSequenceCount = 22;
	constexpr uint8_t PUSVersion = 0x20U;
	constexpr uint8_t AllAcknowledgementFlags = 0x0FU;
	const int acknowledgementFlags = GENERATE(range(0x00, 0x10));
	Message message(TestService::ServiceType, TestService::MessageType::AreYouAliveTest, Message::TC, ApplicationId, SourceId);
	message.packetSequenceCount = PacketSequenceCount;
	message.acknowledgementFlags = acknowledgementFlags;

	String<CCSDSMaxMessageSize> createdPacket = MessageParser::compose(message);
	CHECK(static_cast<uint8_t>(createdPacket[CCSDSPrimaryHeaderSize]) == (PUSVersion | acknowledgementFlags));

	Message parsedMessage = MessageParser::parse(viewBytes(createdPacket));
	CHECK(parsedMessage.acknowledgementFlags == acknowledgementFlags);

	String<CCSDSMaxMessageSize> recomposedPacket = MessageParser::compose(parsedMessage);
	CHECK(recomposedPacket.size() == createdPacket.size());
	CHECK(memcmp(recomposedPacket.data(), createdPacket.data(), createdPacket.size()) == 0);

	Message messageWithOtherFlags = parsedMessage;
	messageWithOtherFlags.acknowledgementFlags ^= AllAcknowledgementFlags;
	CHECK_FALSE(parsedMessage == messageWithOtherFlags);

	Message messageWithExtraBits = message;
	messageWithExtraBits.acknowledgementFlags |= 0xF0U;
	CHECK(MessageParser::compose(messageWithExtraBits) == createdPacket);
}

TEST_CASE("TC packet too short returns empty message", "[MessageParser]") {
    uint8_t packet[] = {0x18, 0x07, 0xe0};
    Message message = MessageParser::parse(packet);

	// Verify it's a default constructed message
    CHECK(message.serviceType == 0);
    CHECK(message.messageType == 0);
    CHECK(message.dataSize == 0);
    CHECK(message.packetSequenceCount == 0);
    CHECK(message.sourceId == 0);
    CHECK(ServiceTests::thrownError(ErrorHandler::UnacceptablePacket));
}

/**
 * Creates a valid packet of the given type, with a packet data field of @p packetDataFieldSize bytes.
 */
static std::vector<uint8_t> createPacket(Message::PacketType packetType, uint32_t packetDataFieldSize) {
	std::vector<uint8_t> packet(CCSDSPrimaryHeaderSize + packetDataFieldSize, 0);
	packet[0] = (packetType == Message::TC) ? 0x18 : 0x08;
	packet[2] = 0xc0;
	packet[4] = (packetDataFieldSize - 1) >> 8;
	packet[5] = (packetDataFieldSize - 1) & 0xFF;
	packet[6] = ECSSPUSVersion << 4;
	packet[7] = TestService::ServiceType;
	packet[8] = TestService::MessageType::AreYouAliveTest;

	if constexpr (ECSSCRCIncluded) {
		uint16_t crc = CRCHelper::calculateCRC(packet.data(), packet.size() - CRCHelper::CRCField);
		packet[packet.size() - 2] = static_cast<uint8_t>(crc >> 8);
		packet[packet.size() - 1] = static_cast<uint8_t>(crc & 0xFF);
	}

	return packet;
}

TEST_CASE("Packet whose data does not fit in a message returns empty message", "[MessageParser]") {
	for (auto packetType: {Message::TC, Message::TM}) {
		uint32_t otherFields = (packetType == Message::TC) ? ECSSSecondaryTCHeaderSize : ECSSSecondaryTMHeaderSize;
		if constexpr (ECSSCRCIncluded) {
			otherFields += CRCHelper::CRCField;
		}

		auto packetThatFits = createPacket(packetType, otherFields + ECSSMaxMessageSize);
		Message message = MessageParser::parse(packetThatFits);
		CHECK(message.serviceType == TestService::ServiceType);
		CHECK(message.dataSize == ECSSMaxMessageSize);
		CHECK(ServiceTests::hasNoErrors());

		uint32_t const largestPacketDataFieldSize = std::numeric_limits<uint16_t>::max() + 1;
		for (uint32_t packetDataFieldSize: {otherFields + ECSSMaxMessageSize + 1U, largestPacketDataFieldSize}) {
			auto packet = createPacket(packetType, packetDataFieldSize);
			Message rejectedMessage = MessageParser::parse(packet);

			CHECK(rejectedMessage.serviceType == 0);
			CHECK(rejectedMessage.dataSize == 0);
			CHECK(ServiceTests::thrownError(ErrorHandler::UnacceptableMessage));
			ServiceTests::resetErrors();
		}
	}
}

TEST_CASE("Nested packet parsing reports no failed acceptance", "[MessageParser]") {
	constexpr uint32_t MissingBytes = 1;
	for (auto packetType: {Message::TC, Message::TM}) {
		uint32_t otherFields = (packetType == Message::TC) ? ECSSSecondaryTCHeaderSize : ECSSSecondaryTMHeaderSize;
		if constexpr (ECSSCRCIncluded) {
			otherFields += CRCHelper::CRCField;
		}

		const std::vector<uint8_t> Packet = createPacket(packetType, otherFields);
		CHECK(MessageParser::parseNested(Packet) == MessageParser::parse(Packet));
		CHECK(ServiceTests::hasNoErrors());

		const std::vector<uint8_t> ShortPacket = createPacket(packetType, otherFields - MissingBytes);
		CHECK(MessageParser::parseNested(ShortPacket) == Message());
		CHECK(ServiceTests::hasNoErrors());
	}
}

TEST_CASE("Report a failed acceptance for an invalid secondary header", "[MessageParser]") {
	constexpr char UnsupportedPUSVersion = 0;
	constexpr uint64_t SingleError = 1;

	SECTION("Unsupported PUS version in a TC or TM packet") {
		const auto packetType = GENERATE(Message::TC, Message::TM);
		constexpr ApplicationProcessId RequestApplicationId = ApplicationId + 1;
		constexpr SequenceCount RequestSequenceCount = 42;
		constexpr size_t RequestIdSize = 4;
		Message request(TestService::ServiceType, TestService::MessageType::AreYouAliveTest, packetType, RequestApplicationId);
		request.packetSequenceCount = RequestSequenceCount;
		String<CCSDSMaxMessageSize> packet = MessageParser::compose(request);
		packet[CCSDSPrimaryHeaderSize] = UnsupportedPUSVersion;
		ServiceTests::updateCRC(packet);

		CHECK(MessageParser::parseNested(viewBytes(packet)) == Message());
		CHECK(ServiceTests::hasNoErrors());
		CHECK(MessageParser::parse(viewBytes(packet)) == Message());
		CHECK(ServiceTests::countErrors() == SingleError);
		CHECK(ServiceTests::thrownError(ErrorHandler::UnsupportedPUSVersion));
		REQUIRE(ServiceTests::hasOneMessage());
		Message report = ServiceTests::get(0);
		CHECK(ServiceTests::isVerificationReportOf(report, request));
		CHECK(report.messageType == RequestVerificationService::MessageType::FailedAcceptanceReport);
		REQUIRE(report.dataSize == RequestIdSize + sizeof(ErrorCode));
		report.skipBytes(RequestIdSize);
		CHECK(report.read<ErrorCode>() == ErrorHandler::UnsupportedPUSVersion);
	}

	SECTION("Without a primary header") {
		const Message Request(TestService::ServiceType, TestService::MessageType::AreYouAliveTest, Message::TC, ApplicationId);
		String<CCSDSMaxMessageSize> ecssRequest = MessageParser::composeECSS(Request, ECSSTCRequestStringSize);
		ecssRequest.front() = UnsupportedPUSVersion;

		CHECK(MessageParser::parseECSSTC(viewBytes(ecssRequest)) == Message());
		CHECK(ServiceTests::countErrors() == SingleError);
		CHECK(ServiceTests::thrownError(ErrorHandler::UnsupportedPUSVersion));
	}

	SECTION("Shorter than a secondary header") {
		constexpr size_t MissingBytes = 1;
		const Message Request(TestService::ServiceType, TestService::MessageType::AreYouAliveTest, Message::TC, ApplicationId);
		const String<CCSDSMaxMessageSize> ECSSRequest = MessageParser::composeECSS(Request);

		CHECK(MessageParser::parseECSSTC(viewBytes(ECSSRequest).first(ECSSSecondaryTCHeaderSize - MissingBytes)) == Message());
		CHECK(ServiceTests::countErrors() == SingleError);
		CHECK(ServiceTests::thrownError(ErrorHandler::UnacceptableMessage));
	}
}

TEST_CASE("TC message parsing detects a bit flip by CRC", "[MessageParser]") {
    if constexpr (ECSSCRCIncluded) {
        uint8_t packet[] = {0x18, 0x07, 0xe0, 0x07, 0x00, 0x0b, 0x20, 0x81,
                            0x1f, 0x00, 0x00, 0x68, 0x65, 0x6c, 0x6c, 0x6f, 0x9b, 0xe8};
		const char expectedData[] = "hello";

        // Verify it parses correctly before flipping
        Message validMessage = MessageParser::parse(packet);
        CHECK(validMessage.packetType == Message::TC);
        CHECK(validMessage.applicationId == 7);
        CHECK(validMessage.packetSequenceCount == 8199);
        CHECK(validMessage.serviceType == 129);
        CHECK(validMessage.messageType == 31);
        CHECK(validMessage.dataSize == std::strlen(expectedData));
        CHECK(memcmp(validMessage.data.begin(), expectedData, validMessage.dataSize) == 0);
        ServiceTests::resetErrors();

        // Flip a bit in the payload and verify CRC catches it (returning a default constructed message)
        packet[11] ^= 0x01;
        Message corruptedMessage = MessageParser::parse(packet);

        CHECK(corruptedMessage.serviceType == 0);
        CHECK(corruptedMessage.messageType == 0);
        CHECK(corruptedMessage.dataSize == 0);
        CHECK(corruptedMessage.packetSequenceCount == 0);
        CHECK(ServiceTests::thrownError(ErrorHandler::InvalidCRC));
    }
}

TEST_CASE("TC message initialization and consistency explicit constructor", "[MessageParser]") {
	Message message(129, 31, Message::TC, 7, 55);
	message.packetSequenceCount = 8199;
	
	String<10> sourceString = "helloworld";
	message.appendString(sourceString);

	CHECK(message.dataSize == sourceString.size());

	String<CCSDSMaxMessageSize> createdPacket = MessageParser::compose(message);
	
	// For TC, sourceId corresponds to bytes 3 and 4 of the ECSS secondary header,
	// meaning bytes 9 and 10 of the created packet.
	CHECK(static_cast<uint8_t>(createdPacket[9]) == (55 >> 8));
	CHECK(static_cast<uint8_t>(createdPacket[10]) == (55 & 0xFF));

	Message parsedMessage = MessageParser::parse(viewBytes(createdPacket));

	CHECK(parsedMessage.packetType == message.packetType);
	CHECK(parsedMessage.applicationId == message.applicationId);
	CHECK(parsedMessage.packetSequenceCount == message.packetSequenceCount);
	CHECK(parsedMessage.serviceType == message.serviceType);
	CHECK(parsedMessage.messageType == message.messageType);
	CHECK(parsedMessage.sourceId == message.sourceId);
	CHECK(parsedMessage.sourceId == 55);
	CHECK(parsedMessage.dataSize == message.dataSize);
	CHECK(memcmp(parsedMessage.data.begin(), message.data.begin(), message.dataSize) == 0);
}

TEST_CASE("TM message initialization and consistency explicit constructor", "[MessageParser]") {
	Message message(22, 17, Message::TM, 2, 42);
	message.packetSequenceCount = 77;
	
	String<7> sourceString = "hellohi";
	message.appendString(sourceString);

	CHECK(message.dataSize == sourceString.size());

	String<CCSDSMaxMessageSize> createdPacket = MessageParser::compose(message);

	// For TM, destinationId corresponds to bytes 5 and 6 of the ECSS secondary header,
	// meaning bytes 11 and 12 of the created packet.
	CHECK(static_cast<uint8_t>(createdPacket[11]) == (42 >> 8));
	CHECK(static_cast<uint8_t>(createdPacket[12]) == (42 & 0xFF));

	Message parsedMessage = MessageParser::parse(viewBytes(createdPacket));

	CHECK(parsedMessage.packetType == message.packetType);
	CHECK(parsedMessage.applicationId == message.applicationId);
	CHECK(parsedMessage.packetSequenceCount == message.packetSequenceCount);
	CHECK(parsedMessage.serviceType == message.serviceType);
	CHECK(parsedMessage.messageType == message.messageType);
	CHECK(parsedMessage.destinationId == message.destinationId);
	CHECK(parsedMessage.destinationId == 42);
	CHECK(parsedMessage.dataSize == message.dataSize);
	CHECK(memcmp(parsedMessage.data.begin(), message.data.begin(), message.dataSize) == 0);
}

TEST_CASE("Packet size from the primary header", "[MessageParser]") {
	SECTION("An incomplete primary header does not specify a size") {
		const etl::array<uint8_t, CCSDSPrimaryHeaderSize> Header = {};
		for (size_t length = 0; length < Header.size(); ++length) {
			const etl::span<const uint8_t> PartialHeader(Header.data(), length);
			CHECK(not MessageParser::readPacketSize(PartialHeader).has_value());
		}
		CHECK(ServiceTests::hasNoErrors());
	}

	SECTION("Composed packet") {
		const Message Request(TestService::ServiceType, TestService::MessageType::AreYouAliveTest, Message::TC, ApplicationId);
		const String<CCSDSMaxMessageSize> Packet = MessageParser::compose(Request);

		CHECK(MessageParser::readPacketSize(viewBytes(Packet).first(CCSDSPrimaryHeaderSize)) == Packet.size());
		CHECK(MessageParser::readPacketSize(viewBytes(Packet)) == Packet.size());
	}

	SECTION("Largest packet data length") {
		constexpr uint32_t LargestPacketDataFieldSize = std::numeric_limits<uint16_t>::max() + 1;
		const std::vector<uint8_t> Packet = createPacket(Message::TC, LargestPacketDataFieldSize);

		CHECK(MessageParser::readPacketSize(Packet) == Packet.size());
	}
}

TEST_CASE("An embedded packet must fit in the received data", "[MessageParser]") {
	const Message Action(TestService::ServiceType, TestService::MessageType::AreYouAliveTest, Message::TC, ApplicationId);
	const auto Packet = MessageParser::compose(Action);
	Message message(EventActionService::ServiceType, EventActionService::MessageType::AddEventAction, Message::TC, ApplicationId);
	message.appendUint8(1);
	const auto Position = message.dataSize;
	CHECK(MessageParser::packetAt(message, Position).empty());
	CHECK(MessageParser::packetAt(message, Position + 1).empty());

	message.appendString(Packet);
	message.appendString(Packet);
	const auto First = MessageParser::packetAt(message, Position);
	REQUIRE(First.size() == Packet.size());
	CHECK(MessageParser::parseNested(First) == Action);
	CHECK(MessageParser::packetAt(message, Position + First.size()).size() == Packet.size());

	--message.dataSize;
	CHECK(MessageParser::packetAt(message, Position + First.size()).empty());
	message.dataSize = message.data.size() + 1;
	CHECK(MessageParser::packetAt(message, Position).empty());
	CHECK(ServiceTests::hasNoErrors());
}
