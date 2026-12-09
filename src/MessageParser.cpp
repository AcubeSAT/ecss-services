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

uint32_t MessageParser::readPacketSize(const uint8_t* data) {
	return CCSDSPrimaryHeaderSize + ((static_cast<uint32_t>(data[4]) << 8U) | data[5]) + 1U;
}

Message MessageParser::parse(const uint8_t* data, uint32_t length) {
	return parsePacket(data, length, true);
}

Message MessageParser::parseNested(const etl::span<const uint8_t>& packet) {
	return parsePacket(packet.data(), packet.size(), false);
}

Message MessageParser::parsePacket(const uint8_t* data, uint32_t length, bool reportFailedAcceptance) {
	// TODO(#59): Proper error handling if assert fails
	if (not ASSERT_INTERNAL(length >= CCSDSPrimaryHeaderSize, ErrorHandler::UnacceptablePacket)) {
		return {};
	}

	uint16_t const packetHeaderIdentification = (data[0] << 8) | data[1];
	uint16_t const packetSequenceControl = (data[2] << 8) | data[3];
	uint32_t const PacketDataLength = readPacketSize(data) - CCSDSPrimaryHeaderSize;

	// Individual fields of the CCSDS Space Packet primary header
	uint8_t const versionNumber = data[0] >> 5;
	Message::PacketType const packetType = ((data[0] & 0x10) == 0) ? Message::TM : Message::TC;
	bool const secondaryHeaderFlag = (data[0] & 0x08U) != 0U;
	ApplicationProcessId const APID = packetHeaderIdentification & static_cast<ApplicationProcessId>(0x07ff);
	auto sequenceFlags = static_cast<uint8_t>(packetSequenceControl >> 14);
	SequenceCount const packetSequenceCount = packetSequenceControl & (~0xc000U); // keep last 14 bits

	// Returning an internal error, since the Message is not available yet
	// TODO(#59): Proper error handling if assert fails
	if (not ASSERT_INTERNAL(versionNumber == 0U, ErrorHandler::UnacceptablePacket)) {
		return {};
	}
	if (not ASSERT_INTERNAL(secondaryHeaderFlag, ErrorHandler::UnacceptablePacket)) {
		return {};
	}
	if (not ASSERT_INTERNAL(sequenceFlags == 0x3U, ErrorHandler::UnacceptablePacket)) {
		return {};
	}
	if (not ASSERT_INTERNAL(PacketDataLength == (length - CCSDSPrimaryHeaderSize), ErrorHandler::UnacceptablePacket)) {
		return {};
	}

	Message message(0, 0, packetType, APID);
	message.packetSequenceCount = packetSequenceCount;

	uint16_t payloadLength = PacketDataLength;
	if constexpr (ECSSCRCIncluded) {
		if (not ASSERT_INTERNAL(PacketDataLength >= CRCHelper::CRCField, ErrorHandler::UnacceptablePacket)) {
			return {};
		}

		if (not ASSERT_INTERNAL(CRCHelper::validateCRC(data, length), ErrorHandler::InvalidCRC)) {
			return {};
		}

		payloadLength -= CRCHelper::CRCField;
	}

	const auto SecondaryHeader = (packetType == Message::TC) ? parseECSSTCHeader(data + CCSDSPrimaryHeaderSize, payloadLength, message)
	                                                         : parseECSSTMHeader(data + CCSDSPrimaryHeaderSize, payloadLength, message);
	if (not SecondaryHeader.has_value()) {
		if (reportFailedAcceptance) {
			ErrorHandler::reportError(message, SecondaryHeader.error());
		}
		return {};
	}

	return message;
}

etl::expected<void, ErrorHandler::AcceptanceErrorType> MessageParser::parseECSSTCHeader(const uint8_t* data, uint32_t length, Message& message) {
	if ((length < ECSSSecondaryTCHeaderSize) or (length > (ECSSSecondaryTCHeaderSize + ECSSMaxMessageSize))) {
		return etl::unexpected<ErrorHandler::AcceptanceErrorType>(ErrorHandler::UnacceptableMessage);
	}

	// Individual fields of the TC header
	uint8_t const pusVersion = data[0] >> 4;
	uint8_t const AcknowledgementFlags = data[0] & 0x0FU;
	ServiceTypeNum const serviceType = data[1];
	MessageTypeNum const messageType = data[2];
	ApplicationProcessUserId const sourceId = (data[3] << 8) + data[4];

	if (pusVersion != 2U) {
		return etl::unexpected<ErrorHandler::AcceptanceErrorType>(ErrorHandler::UnacceptableMessage);
	}

	// Remove the length of the header
	length -= ECSSSecondaryTCHeaderSize;

	// Copy the data to the message
	message.serviceType = serviceType;
	message.messageType = messageType;
	message.sourceId = sourceId;
	message.acknowledgementFlags = AcknowledgementFlags;
	std::copy(data + ECSSSecondaryTCHeaderSize, data + ECSSSecondaryTCHeaderSize + length, message.data.begin());
	message.dataSize = length;

	return {};
}

Message MessageParser::parseECSSTC(String<ECSSTCRequestStringSize> data) {
	return parseECSSTC(etl::span<const uint8_t>(reinterpret_cast<const uint8_t*>(data.data()), data.size()));
}

Message MessageParser::parseECSSTC(const etl::span<const uint8_t>& data) {
	Message message;
	message.packetType = Message::TC;
	const auto SecondaryHeader = parseECSSTCHeader(data.data(), data.size(), message);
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
		header[0] = ECSSPUSVersion << 4U; // Assign the pusVersion = 2
		header[0] |= (message.acknowledgementFlags & 0x0FU);
		header[1] = message.serviceType;
		header[2] = message.messageType;
		header[3] = message.sourceId >> 8U;
		header[4] = message.sourceId;
	} else {
		header[0] = ECSSPUSVersion << 4U; // Assign the pusVersion = 2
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

	// First, compose the ECSS part
	String<CCSDSMaxMessageSize> ecssMessage = MessageParser::composeECSS(message);

	// TODO(#59): Proper error handling if assert fails
	// Sanity check that there is enough space for the string
	if (not ASSERT_INTERNAL((ecssMessage.size() + CCSDSPrimaryHeaderSize) <= CCSDSMaxMessageSize, ErrorHandler::StringTooLarge)) {
		return {""};
	}

	// Parts of the header
	ApplicationProcessId packetId = message.applicationId;
	packetId |= (1U << 11U);                                              // Secondary header flag
	packetId |= (message.packetType == Message::TC) ? (1U << 12U) : (0U); // Ignore-MISRA
	SequenceCount const packetSequenceControl = message.packetSequenceCount | (3U << 14U);
	uint16_t packetDataLength = ecssMessage.size() - 1;

	if constexpr (ECSSCRCIncluded) {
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
	ccsdsMessage.append(ecssMessage);


	if constexpr (ECSSCRCIncluded) {
		const CRCSize crcField = CRCHelper::calculateCRC(reinterpret_cast<uint8_t*>(ccsdsMessage.data()), CCSDSPrimaryHeaderSize + ecssMessage.size());
		etl::array<uint8_t, CRCHelper::CRCField> crcMessage = {static_cast<uint8_t>(crcField >> 8U), static_cast<uint8_t>
		                                            (crcField &  0xFF)};
		ccsdsMessage.append(crcMessage.data(), crcMessage.size());
	}

	return ccsdsMessage;
}

etl::expected<void, ErrorHandler::AcceptanceErrorType> MessageParser::parseECSSTMHeader(const uint8_t* data, uint16_t length, Message& message) {
	if ((length < ECSSSecondaryTMHeaderSize) or (length > (ECSSSecondaryTMHeaderSize + ECSSMaxMessageSize))) {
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

	if (pusVersion != 2U) {
		return etl::unexpected<ErrorHandler::AcceptanceErrorType>(ErrorHandler::UnacceptableMessage);
	}

	// Remove the length of the header
	length -= ECSSSecondaryTMHeaderSize;

	// Copy the data to the message
	message.serviceType = serviceType;
	message.messageType = messageType;
	message.messageTypeCounter = messageTypeCounter;
	message.timeReferenceStatus = timeReferenceStatus;
	message.destinationId = destinationId;
	message.timeTag = Time::DefaultCUC(std::chrono::duration<uint32_t, Time::DefaultCUC::Ratio>(timeTagTicks));
	std::copy(data + ECSSSecondaryTMHeaderSize, data + ECSSSecondaryTMHeaderSize + length, message.data.begin());
	message.dataSize = length;

	return {};
}
// NOLINTEND(cppcoreguidelines-avoid-magic-numbers)
