#include "MessageParser.hpp"
#include <ServicePool.hpp>
#include "ErrorHandler.hpp"
#include "Helpers/CRCHelper.hpp"
#include "Services/RequestVerificationService.hpp"
#include "macros.hpp"

// NOLINTBEGIN(cppcoreguidelines-avoid-magic-numbers) The reason is that we do a lot of bit shifts
static_assert(sizeof(ServiceTypeNum) == 1);

static_assert(sizeof(MessageTypeNum) == 1);

void MessageParser::execute(Message& message) { //cppcheck-suppress[constParameter,constParameterReference]
	if (message.applicationId == Message::IdleApplicationId) {
		return;
	}

	switch (message.serviceType) {

#ifdef SERVICE_HOUSEKEEPING
		case HousekeepingService::ServiceType:
			Services.housekeeping.execute(message);
			break;
#endif

#ifdef SERVICE_PARAMETERSTATISTICS
		case ParameterStatisticsService::ServiceType:
			Services.parameterStatistics.execute(message);
			break;
#endif

#ifdef SERVICE_EVENTREPORT
		case EventReportService::ServiceType:
			Services.eventReport.execute(message);
			break;
#endif

#ifdef SERVICE_MEMORY
		case MemoryManagementService::ServiceType:
			Services.memoryManagement.execute(message);
			break;
#endif

#ifdef SERVICE_FUNCTION
		case FunctionManagementService::ServiceType:
			Services.functionManagement.execute(message);
			break;
#endif

#ifdef SERVICE_TIMESCHEDULING
		case TimeBasedSchedulingService::ServiceType:
			Services.timeBasedScheduling.execute(message);
			break;
#endif

#ifdef SERVICE_STORAGEANDRETRIEVAL
		case StorageAndRetrievalService::ServiceType:
			Services.storageAndRetrieval.execute(message);
			break;
#endif

#ifdef SERVICE_ONBOARDMONITORING
		case OnBoardMonitoringService::ServiceType:
			Services.onBoardMonitoringService.execute(message);
			break;
#endif

#ifdef SERVICE_TEST
		case TestService::ServiceType:
			Services.testService.execute(message);
			break;
#endif

#ifdef SERVICE_EVENTACTION
		case EventActionService::ServiceType:
			Services.eventAction.execute(message);
			break;
#endif

#ifdef SERVICE_PARAMETER
		case ParameterService::ServiceType:
			Services.parameterManagement.execute(message);
			break;
#endif

#ifdef SERVICE_REALTIMEFORWARDINGCONTROL
		case RealTimeForwardingControlService::ServiceType:
			Services.realTimeForwarding.execute(message);
			break;
#endif

#ifdef SERVICE_FILE_MANAGEMENT
		case FileManagementService::ServiceType:
			Services.fileManagement.execute(message); // ST[23]
			break;
#endif
		default:
			ErrorHandler::reportInternalError(ErrorHandler::OtherMessageType);
	}
}

etl::optional<uint32_t> MessageParser::readPacketSize(const etl::span<const uint8_t>& packet) {
	static_assert(CCSDSPrimaryHeaderSize >= 6U, "The CCSDS primary header must include the packet data length field");
	if (packet.size() < CCSDSPrimaryHeaderSize) {
		return etl::nullopt;
	}
	return CCSDSPrimaryHeaderSize + ((static_cast<uint32_t>(packet[4]) << 8U) | packet[5]) + 1U;
}

etl::span<const uint8_t> MessageParser::packetAt(const Message& message, uint32_t position) {
	if (message.dataSize > message.data.size() or position >= message.dataSize) {
		return {};
	}
	const etl::span<const uint8_t> Remaining(message.data.data() + position, message.dataSize - position);
	const auto PacketSize = readPacketSize(Remaining);
	if (not PacketSize or *PacketSize > Remaining.size()) {
		return {};
	}
	return Remaining.first(*PacketSize);
}

Message MessageParser::parse(const etl::span<const uint8_t>& packet) {
	return parsePacket(packet, true);
}

Message MessageParser::parseNested(const etl::span<const uint8_t>& packet) {
	return parsePacket(packet, false);
}

Message MessageParser::parsePacket(const etl::span<const uint8_t>& packet, bool reportFailedAcceptance) {
	const auto PacketSize = readPacketSize(packet);
	if (not ASSERT_INTERNAL(PacketSize and *PacketSize == packet.size(), ErrorHandler::UnacceptablePacket)) {
		return {};
	}

	uint16_t const packetHeaderIdentification = (packet[0] << 8) | packet[1];
	uint16_t const packetSequenceControl = (packet[2] << 8) | packet[3];
	uint32_t const PacketDataLength = *PacketSize - CCSDSPrimaryHeaderSize;

	// Individual fields of the CCSDS Space Packet primary header
	uint8_t const versionNumber = packet[0] >> 5;
	Message::PacketType const packetType = ((packet[0] & 0x10) == 0) ? Message::TM : Message::TC;
	bool const secondaryHeaderFlag = (packet[0] & 0x08U) != 0U;
	ApplicationProcessId const APID = packetHeaderIdentification & static_cast<ApplicationProcessId>(0x07ff);
	auto sequenceFlags = static_cast<uint8_t>(packetSequenceControl >> 14);
	SequenceCount const packetSequenceCount = packetSequenceControl & (~0xc000U); // keep last 14 bits

	// Returning an internal error, since the Message is not available yet
	// TODO(#59): Proper error handling if assert fails
	if (not ASSERT_INTERNAL(versionNumber == 0U, ErrorHandler::UnacceptablePacket)) {
		return {};
	}
	const bool Idle = APID == Message::IdleApplicationId;
	const bool ValidHeader = Idle ? packetType == Message::TM and not secondaryHeaderFlag : secondaryHeaderFlag;
	if (not ASSERT_INTERNAL(ValidHeader, ErrorHandler::UnacceptablePacket)) {
		return {};
	}
	if (not ASSERT_INTERNAL(sequenceFlags == 0x3U, ErrorHandler::UnacceptablePacket)) {
		return {};
	}

	Message message(0, 0, packetType, APID);
	message.packetSequenceCount = packetSequenceCount;
	if (Idle) {
		return message;
	}

	uint32_t payloadLength = PacketDataLength;
	if constexpr (ECSSCRCIncluded) {
		if (not ASSERT_INTERNAL(PacketDataLength >= CRCHelper::CRCField, ErrorHandler::UnacceptablePacket)) {
			return {};
		}

		if (not ASSERT_INTERNAL(CRCHelper::validateCRC(packet.data(), packet.size()), ErrorHandler::InvalidCRC)) {
			return {};
		}

		payloadLength -= CRCHelper::CRCField;
	}

	const etl::span<const uint8_t> SecondaryHeaderAndData = packet.subspan(CCSDSPrimaryHeaderSize, payloadLength);
	const auto SecondaryHeader = (packetType == Message::TC) ? parseECSSTCHeader(SecondaryHeaderAndData, message)
	                                                         : parseECSSTMHeader(SecondaryHeaderAndData, message);
	if (not SecondaryHeader.has_value()) {
		if (reportFailedAcceptance) {
			ErrorHandler::reportError(message, SecondaryHeader.error());
		}
		return {};
	}

	return message;
}

etl::expected<void, ErrorHandler::AcceptanceErrorType> MessageParser::parseECSSTCHeader(const etl::span<const uint8_t>& data, Message& message) {
	if ((data.size() < ECSSSecondaryTCHeaderSize) or (data.size() > (ECSSSecondaryTCHeaderSize + ECSSMaxMessageSize))) {
		return etl::unexpected<ErrorHandler::AcceptanceErrorType>(ErrorHandler::UnacceptableMessage);
	}

	// Individual fields of the TC header
	uint8_t const pusVersion = data[0] >> 4;
	uint8_t const AcknowledgementFlags = data[0] & 0x0FU;
	ServiceTypeNum const serviceType = data[1];
	MessageTypeNum const messageType = data[2];
	ApplicationProcessUserId const sourceId = (data[3] << 8) + data[4];

	if (pusVersion != ECSSPUSVersion) {
		return etl::unexpected<ErrorHandler::AcceptanceErrorType>(ErrorHandler::UnsupportedPUSVersion);
	}

	// Copy the data to the message
	message.serviceType = serviceType;
	message.messageType = messageType;
	message.sourceId = sourceId;
	message.acknowledgementFlags = AcknowledgementFlags;
	etl::copy(data.begin() + ECSSSecondaryTCHeaderSize, data.end(), message.data.begin());
	message.dataSize = data.size() - ECSSSecondaryTCHeaderSize;

	return {};
}

Message MessageParser::parseECSSTC(const etl::span<const uint8_t>& data) {
	Message message;
	message.packetType = Message::TC;
	const auto SecondaryHeader = parseECSSTCHeader(data, message);
	if (not SecondaryHeader.has_value()) {
		ErrorHandler::reportError(message, SecondaryHeader.error());
		return {};
	}
	return message;
}

String<CCSDSMaxMessageSize> MessageParser::composeECSS(const Message& message, uint16_t size) {
	// Unfortunately to avoid using VLAs, we will create an array with the maximum size.
	etl::array<uint8_t, ECSSSecondaryTMHeaderSize> header = {};

	if (message.packetType == Message::TC) {
		header[0] = ECSSPUSVersion << 4U;
		header[0] |= (message.acknowledgementFlags & 0x0FU);
		header[1] = message.serviceType;
		header[2] = message.messageType;
		header[3] = message.sourceId >> 8U;
		header[4] = message.sourceId;
	} else {
		header[0] = ECSSPUSVersion << 4U;
		header[0] |= (message.timeReferenceStatus & 0x0FU); // Spacecraft time reference status
		header[1] = message.serviceType;
		header[2] = message.messageType;
		header[3] = static_cast<uint8_t>(message.messageTypeCounter >> 8U);
		header[4] = static_cast<uint8_t>(message.messageTypeCounter & 0xffU);
		header[5] = message.destinationId >> 8U;
		header[6] = message.destinationId;
		uint32_t ticks = message.timeTag.formatAsBytes();
		header[7] = (ticks >> 24) & 0xffU;
		header[8] = (ticks >> 16) & 0xffU;
		header[9] = (ticks >> 8) & 0xffU;
		header[10] = (ticks) & 0xffU;
	}

	String<CCSDSMaxMessageSize> dataString(header.data(), ((message.packetType == Message::TM) ? ECSSSecondaryTMHeaderSize : ECSSSecondaryTCHeaderSize));
	dataString.append(message.data.begin(), message.dataSize);

	// Make sure to reach the requested size
	if (size != 0) {
		if (dataString.size() > size) {
			// Message overflow
			ErrorHandler::reportInternalError(ErrorHandler::NestedMessageTooLarge);
		} else if (dataString.size() < size) {
			// Append some 0s
			dataString.append(size - dataString.size(), 0);
		} else {
			// The message has an equal size to the requested one - do nothing
		}
	}

	return dataString;
}

String<CCSDSMaxMessageSize> MessageParser::compose(const Message& message) {
	etl::array<uint8_t, CCSDSPrimaryHeaderSize> header = {};
	const bool Idle = message.applicationId == Message::IdleApplicationId;
	if (Idle and not ASSERT_INTERNAL(message.packetType == Message::TM, ErrorHandler::UnacceptablePacket)) {
		return {""};
	}

	constexpr uint8_t IdleData[] = {0};
	const bool IncludeCRC = ECSSCRCIncluded and not Idle;
	const auto PacketData = Idle ? String<CCSDSMaxMessageSize>(IdleData, sizeof(IdleData)) : composeECSS(message);

	// TODO(#59): Proper error handling if assert fails
	// Sanity check that there is enough space for the string
	if (not ASSERT_INTERNAL((PacketData.size() + CCSDSPrimaryHeaderSize) <= CCSDSMaxMessageSize, ErrorHandler::StringTooLarge)) {
		return {""};
	}

	// Parts of the header
	ApplicationProcessId packetId = message.applicationId;
	if (not Idle) {
		packetId |= (1U << 11U);
	}
	packetId |= (message.packetType == Message::TC) ? (1U << 12U) : (0U); // Ignore-MISRA
	SequenceCount const packetSequenceControl = message.packetSequenceCount | (3U << 14U);
	uint16_t packetDataLength = PacketData.size() - 1;

	if (IncludeCRC) {
		if (not ASSERT_INTERNAL(packetDataLength <= std::numeric_limits<uint16_t>::max() - CRCHelper::CRCField, ErrorHandler::StringTooLarge)) {
			return {""};
		}
		packetDataLength += CRCHelper::CRCField;
	}

	// Compile the header
	header[0] = packetId >> 8U;
	header[1] = packetId & 0xffU;
	header[2] = packetSequenceControl >> 8U;
	header[3] = packetSequenceControl & 0xffU;
	header[4] = packetDataLength >> 8U;
	header[5] = packetDataLength & 0xffU;

	// Compile the final message by appending the header
	String<CCSDSMaxMessageSize> ccsdsMessage(header.data(), CCSDSPrimaryHeaderSize);
	ccsdsMessage.append(PacketData);

	if (IncludeCRC) {
		const CRCSize crcField = CRCHelper::calculateCRC(reinterpret_cast<const uint8_t*>(ccsdsMessage.data()), ccsdsMessage.size());
		etl::array<uint8_t, CRCHelper::CRCField> crcMessage = {static_cast<uint8_t>(crcField >> 8U), static_cast<uint8_t>
		                                            (crcField &  0xFF)};
		ccsdsMessage.append(crcMessage.data(), crcMessage.size());
	}

	return ccsdsMessage;
}

etl::expected<void, ErrorHandler::AcceptanceErrorType> MessageParser::parseECSSTMHeader(const etl::span<const uint8_t>& data, Message& message) {
	if ((data.size() < ECSSSecondaryTMHeaderSize) or (data.size() > (ECSSSecondaryTMHeaderSize + ECSSMaxMessageSize))) {
		return etl::unexpected<ErrorHandler::AcceptanceErrorType>(ErrorHandler::UnacceptableMessage);
	}

	// Individual fields of the TM header
	uint8_t const pusVersion = data[0] >> 4;
	uint8_t const timeReferenceStatus = data[0] & 0x0FU;
	ServiceTypeNum const serviceType = data[1];
	MessageTypeNum const messageType = data[2];
	uint16_t const messageTypeCounter = (data[3] << 8) | data[4];
	ApplicationProcessUserId const destinationId = (data[5] << 8) | data[6];
	uint32_t const timeTagTicks = (static_cast<uint32_t>(data[7]) << 24U) | (static_cast<uint32_t>(data[8]) << 16U) |
	                              (static_cast<uint32_t>(data[9]) << 8U) | data[10];

	if (pusVersion != ECSSPUSVersion) {
		return etl::unexpected<ErrorHandler::AcceptanceErrorType>(ErrorHandler::UnsupportedPUSVersion);
	}

	// Copy the data to the message
	message.serviceType = serviceType;
	message.messageType = messageType;
	message.messageTypeCounter = messageTypeCounter;
	message.timeReferenceStatus = timeReferenceStatus;
	message.destinationId = destinationId;
	message.timeTag = Time::DefaultCUC(std::chrono::duration<uint32_t, Time::DefaultCUC::Ratio>(timeTagTicks));
	etl::copy(data.begin() + ECSSSecondaryTMHeaderSize, data.end(), message.data.begin());
	message.dataSize = data.size() - ECSSSecondaryTMHeaderSize;

	return {};
}
// NOLINTEND(cppcoreguidelines-avoid-magic-numbers)
