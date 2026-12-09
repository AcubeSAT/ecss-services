#ifndef ECSS_SERVICES_MESSAGEPARSER_HPP
#define ECSS_SERVICES_MESSAGEPARSER_HPP

#include "ErrorHandler.hpp"
#include "Helpers/CRCHelper.hpp"
#include "Message.hpp"
#include "etl/array.h"
#include "etl/span.h"
#include <etl/expected.h>

/**
 * The size of a TC packet without application data. It counts the primary header, the secondary header and the CRC
 * when @ref ECSSCRCIncluded is set.
 */
inline constexpr uint16_t MinTCPacketSize = CCSDSPrimaryHeaderSize + ECSSSecondaryTCHeaderSize + (ECSSCRCIncluded ? CRCHelper::CRCField : 0U);

/**
 * A generic class responsible for the execution and the parsing of the incoming telemetry and telecommand
 * packets
 *
 * This class is responsible for converting Packets and Messages to and from the internal representation used in this
 * project. The following hierarchy is used between the different layers on ecss-services:
 *
 * \code
 *                                                       -------------------
 *                                                       | User data field |
 *                                                       -------------------
 *                            ---------------------------                            Application Layer
 *                            | Packet secondary header |
 *                            |      (ECSS header)      |
 *                            ---------------------------                    --------------------------------
 *  -------------------------
 *  | Packet primary header |
 *  |     (CCSDS header)    |                                                          Network Layer
 *  -------------------------
 * \endcode
 *
 * The service data is encapsulated within the, **ECSS packet** which is encapsulated within the **CCSDS packet**.
 * The MessageParser class is responsible for adding and processing both the ECSS and CCSDS headers. The target it uses
 * for the internal representation of all received Telemetry (TM) and Telecommands (TC) is the \ref Message class.
 */

class MessageParser {
public:
	/**
	 * This function takes as input TC packets and calls the proper services' functions that have been
	 * implemented to handle TC packets.
	 *
	 * @param message Contains the necessary parameters to call the suitable subservice
	 */
	static void execute(Message& message);

	/**
	 * Reads the size of a CCSDS packet from the packet data length field of its primary header
	 *
	 * @param data The packet, of at least @ref CCSDSPrimaryHeaderSize bytes
	 * @return The size of the packet, including its primary header
	 */
	static uint32_t readPacketSize(const uint8_t* data);

	/**
	 * Parse a message that contains the CCSDS and ECSS packet headers, as well as the data
	 *
	 * As defined in CCSDS 133.0-B-1
	 *
	 * A secondary header that fails its checks is reported as a failed acceptance of the message.
	 *
	 * @param data The data of the message (not null-terminated)
	 * @param length The size of the message
	 * @return A new object that represents the parsed message
	 */
	static Message parse(const uint8_t* data, uint32_t length);

	/**
	 * Parse a packet that another request carries, without reporting a failed acceptance
	 *
	 * The request that carries the packet reports the failure. Internal errors are logged as in @ref parse.
	 *
	 * @param packet The packet
	 * @return The parsed packet, or an empty message if the packet fails any check
	 */
	static Message parseNested(const etl::span<const uint8_t>& packet);

	/**
	 * Parse data that contains the ECSS packet header, without the CCSDS space packet header
	 *
	 * Note: conversion of char* to unsigned char* should flow without any problems according to
	 * this great analysis:
	 * stackoverflow.com/questions/15078638/can-i-turn-unsigned-char-into-char-and-vice-versa
	 */
	static Message parseECSSTC(String<ECSSTCRequestStringSize> data);

	/**
	 * Parse data that contains the ECSS packet header, without the CCSDS space packet header
	 *
	 * A secondary header failing its checks will be reported as a failed acceptance of the message.
	 *
	 * @param data The secondary header and the application data of a TC packet
	 * @return The parsed message, or an empty message if the secondary header fails its checks
	 */
	static Message parseECSSTC(const etl::span<const uint8_t>& data);

	/**
	 * A pointer doesn't say how many bytes the parser can read.
	 */
	static Message parseECSSTC(const uint8_t* data) = delete;

	/**
	 * @brief Converts a TC or TM message to a message string, appending just the ECSS header
	 * @param message The Message object to be parsed to a String
	 * @param size The wanted size of the message (including the headers). Messages larger than \p size display an
	 * error. Messages smaller than \p size are padded with zeros. When `size = 0`, there is no size limit.
	 * @return A String class containing the parsed Message
	 */
	static String<CCSDSMaxMessageSize> composeECSS(const Message& message, uint16_t size = 0U); // Ignore-MISRA

	/**
	 * @brief Converts a TC or TM message to a packet string, appending the ECSS and then the CCSDS header
	 * @param message The Message object to be parsed to a String
	 * @return A String class containing the parsed Message
	 */
	static String<CCSDSMaxMessageSize> compose(const Message& message);

private:
	/**
	 * Parse a packet for @ref parse and @ref parseNested
	 *
	 * @param reportFailedAcceptance Whether a secondary header that fails its checks is reported as a failed acceptance
	 */
	static Message parsePacket(const uint8_t* data, uint32_t length, bool reportFailedAcceptance);

	/**
	 * Parse the ECSS Telecommand packet secondary header
	 *
	 * As specified in section 7.4.4.1 of the standard
	 *
	 * @param data The data of the header (not null-terminated)
	 * @param length The size of the header
	 * @param message The Message to modify based on the header
	 * @return expected<void> if successful, error code otherwise
	 */
	[[nodiscard]] static etl::expected<void, ErrorHandler::AcceptanceErrorType> parseECSSTCHeader(const uint8_t* data, uint32_t length, Message& message);

	/**
	 * Parse the ECSS Telemetry packet secondary header
	 *
	 * As specified in section 7.4.3.1 of the standard
	 *
	 * @param data The data of the header (not null-terminated)
	 * @param length The size of the header
	 * @param message The Message to modify based on the header
	 * @return expected<void> if successful, error code otherwise
	 */
	[[nodiscard]] static etl::expected<void, ErrorHandler::AcceptanceErrorType> parseECSSTMHeader(const uint8_t* data, uint16_t length, Message& message);
};

#endif // ECSS_SERVICES_MESSAGEPARSER_HPP
