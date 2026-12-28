#ifndef ECSS_SERVICES_MESSAGEPARSER_HPP
#define ECSS_SERVICES_MESSAGEPARSER_HPP

#include "ErrorHandler.hpp"
#include "Helpers/CRCHelper.hpp"
#include "Message.hpp"
#include "etl/array.h"
#include "etl/span.h"
#include <etl/expected.h>
#include <etl/optional.h>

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
	 * @param packet The available bytes at the start of a packet
	 * @return The declared size including the primary header, or no value if the header is incomplete
	 */
	static etl::optional<uint32_t> readPacketSize(const etl::span<const uint8_t>& packet);

	/**
	 * Returns the complete CCSDS packet at byte @p position in the data of @p message.
	 * Returns an empty span if the header or the declared packet extends past the data.
	 */
	static etl::span<const uint8_t> packetAt(const Message& message, uint32_t position);

	/**
	 * Parse a message that contains the CCSDS and ECSS packet headers, as well as the data
	 *
	 * As defined in CCSDS 133.0-B-1
	 *
	 * For an idle packet, keep the APID and sequence count. Ignore the idle data.
	 *
	 * A secondary header that fails its checks is reported as a failed acceptance of the message.
	 *
	 * @param packet The packet
	 * @return A new object that represents the parsed message
	 */
	static Message parse(const etl::span<const uint8_t>& packet);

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
	 * If the secondary header fails its checks, it reports a failed acceptance of the message.
	 *
	 * @param data The secondary header and the application data of a TC packet
	 * @return The parsed message, or an empty message if the secondary header fails its checks
	 */
	static Message parseECSSTC(const etl::span<const uint8_t>& data);

	/**
	 * @brief Converts a TC or TM message to a message string, appending just the ECSS header
	 * @param message The Message object to be parsed to a String
	 * @param size The wanted size of the message (including the headers). Messages larger than \p size display an
	 * error. Messages smaller than \p size are padded with zeros. When `size = 0`, there is no size limit.
	 * @return A String class containing the parsed Message
	 */
	static String<CCSDSMaxMessageSize> composeECSS(const Message& message, uint16_t size = 0U); // Ignore-MISRA

	/**
	 * @brief Compose a CCSDS packet from a TC or TM message.
	 * For an idle packet, append one zero byte to the primary header without an ECSS header or CRC.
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
	static Message parsePacket(const etl::span<const uint8_t>& packet, bool reportFailedAcceptance);

	/**
	 * Parse the ECSS Telecommand packet secondary header
	 *
	 * As specified in section 7.4.4.1 of the standard
	 *
	 * @param data The secondary header and the application data of the TC packet
	 * @param message The Message to modify based on the header
	 * @return expected<void> if successful, error code otherwise
	 */
	[[nodiscard]] static etl::expected<void, ErrorHandler::AcceptanceErrorType> parseECSSTCHeader(const etl::span<const uint8_t>& data, Message& message);

	/**
	 * Parse the ECSS Telemetry packet secondary header
	 *
	 * As specified in section 7.4.3.1 of the standard
	 *
	 * @param data The secondary header and the application data of the TM packet
	 * @param message The Message to modify based on the header
	 * @return expected<void> if successful, error code otherwise
	 */
	[[nodiscard]] static etl::expected<void, ErrorHandler::AcceptanceErrorType> parseECSSTMHeader(const etl::span<const uint8_t>& data, Message& message);
};

#endif // ECSS_SERVICES_MESSAGEPARSER_HPP
