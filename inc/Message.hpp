#ifndef ECSS_SERVICES_PACKET_H
#define ECSS_SERVICES_PACKET_H

#include <Time/TimeStamp.hpp>
#include <cstdint>
#include <etl/String.hpp>
#include <etl/bit.h>
#include <etl/optional.h>
#include <etl/span.h>
#include <etl/wstring.h>
#include <limits>
#include "ECSS_Definitions.hpp"
#include "ErrorHandler.hpp"
#include "Time/Time.hpp"
#include "macros.hpp"

/**
 * A telemetry (TM) or telecommand (TC) message (request/report), as specified in ECSS-E-ST-70-41C
 *
 * @todo (#243) Make sure that a message can't be written to or read from at the same time, or make
 *       readable and writable message different classes
 */
class Message {
public:
	Message() = default;

	/**
	 * @brief Compare two messages
	 * @details Check whether two Message objects are of the same type
	 * @param message1 First message for comparison
	 * @param message2 Second message for comparison
	 * @return A boolean value indicating whether the messages are of the same type
	 */
	static bool isSameType(const Message& message1, const Message& message2) {
		return (message1.packetType == message2.packetType) && (message1.messageType == message2.messageType) &&
		       (message1.serviceType == message2.serviceType);
	}

	/**
	 * @brief Overload the equality operator to compare messages
	 * @details Compare two @ref ::Message objects, based on their contents and type
	 * @param message The message content to compare against
	 * @return The result of comparison
	 */
	bool operator==(const Message& message) const {
		if (dataSize != message.dataSize) {
			return false;
		}

		if (not isSameType(*this, message)) {
			return false;
		}

		if (applicationId != message.applicationId || sourceId != message.sourceId || destinationId != message.destinationId
			|| messageTypeCounter != message.messageTypeCounter || packetSequenceCount != message.packetSequenceCount
			|| timeReferenceStatus != message.timeReferenceStatus || acknowledgementFlags != message.acknowledgementFlags
			|| timeTag != message.timeTag) {
			return false;
		}

		return data == message.data;
	}

	/**
	 * Checks the first \ref Message::dataSize bytes of \p message for equality
	 *
	 * This performs an equality check for the first `[0, this->dataSize)` bytes of two messages. Useful to compare
	 * two messages that have the same content, but one of which does not know its length.
	 *
	 * @param message The message to check. Its `dataSize` must be smaller than the object calling the function
	 * @return False if the messages are not of the same type, if `message.dataSize < this->dataSize`, or if the first
	 * `this->dataSize` bytes are not equal between the two messages.
	 */
	bool bytesEqualWith(const Message& message) const {
		if (message.dataSize < dataSize) {
			return false;
		}

		if (not isSameType(*this, message)) {
			return false;
		}

		return data == message.data;
	}

	enum PacketType {
		TM = 0, ///< Telemetry
		TC = 1  ///< Telecommand
	};

	// The service and message IDs are 8 bits (5.3.1b, 5.3.3.1d)
	uint8_t serviceType = 0;
	uint8_t messageType = 0;

	// As specified in CCSDS 133.0-B-1 (TM or TC)
	PacketType packetType = PacketType::TM;

	/**
	 * Reserve the all-ones APID for CCSDS idle packets.
	 */
	inline static constexpr ApplicationProcessId IdleApplicationId = 0x07FFU;

	/**
	 * The application process ID of the message added in the primary header and acting as
	 * - The source ID of a TM packet
	 * - The destination ID of a TC packet
	 * as described in 7.4.1 / 5.4.2.1c
	 *
	 * Maximum value of 2046 (5.4.2.1c)
	 */
	ApplicationProcessId applicationId = ApplicationId;

	/**
	 * The source ID of a TC message, added in the TC secondary header (5.4.2.1d) / (7.4.4.1b)
	 *
	 * Maximum value of 65535 (5.4.2.1e)
	 */
	ApplicationProcessUserId sourceId = 0;

	/**
	 * The destination ID of a TM message, added in the TM secondary header (5.4.2.1d) / (7.4.3.1b)
	 *
	 * Maximum value of 65535 (5.4.2.1e)
	 */
	ApplicationProcessUserId destinationId = 0;

	//> 7.4.3.1d
	/**
	 * The spacecraft time reference status field for the secondary header of a TM,
	 * as defined in 7.4.3.1d.
	 * The actual size is 4 bits, but a full byte is used with a mask for simplicity.
	 * The embedded software supplies the status before transmission. The defined values are:
	 * - 0: Time not set since power-up
	 * - 1: Time set from ground
	 * - 2: Time recovered from another subsystem
	 */
	uint8_t timeReferenceStatus = 0;

	/**
	 * The bits of @ref acknowledgementFlags. Set a bit to request the matching success report of ST[01] (5.4.11.2.2a).
	 * Bit 0 in 7.4.4.1d is the most significant one.
	 */
	enum AcknowledgementFlag : uint8_t {
		AcknowledgeAcceptance = 0b0001,
		AcknowledgeStart = 0b0010,
		AcknowledgeProgress = 0b0100,
		AcknowledgeCompletion = 0b1000
	};

	/**
	 * The acknowledgement flags of a TC message, added in the TC secondary header (7.4.4.1b) / (7.4.4.1d)
	 *
	 * The actual size is 4 bits, but a full byte is used with a mask for simplicity.
	 */
	uint8_t acknowledgementFlags = 0;

	//> 7.4.3.1b
	uint16_t messageTypeCounter = 0;

	//> 7.4.1, as defined in CCSDS 133.0-B-1
	uint16_t packetSequenceCount = 0;

	/**
	 * The time tag of a TM, which its packet carries in the time field of the secondary header (5.4.2.1f, 7.4.3.1k).
	 * finalize() sets it to the on-board time, after the values of the report are collected (5.4.2.1g).
	 */
	Time::DefaultCUC timeTag{};

	// TODO (#205): Find out if we need more than 16 bits for this
	uint16_t dataSize = 0;


	/**
	 * Pointer to the contents of the message (excluding the PUS header)
	 * We allocate this data statically, in order to make sure there is predictability in the
	 * handling and storage of messages
	 *
	 * @note This is initialized to 0 in order to prevent any mishaps with non-properly initialized values. \ref
	 * Message::appendBits() relies on this in order to easily OR the requested bits.
	 */
	etl::array<uint8_t, ECSSMaxMessageSize> data = {};

	uint8_t currentBit = 0;

	//> Next byte to read for read...() functions
	uint16_t readPosition = 0;

	/**
	 * Appends the least significant \p numBits from \p data to the message
	 *
	 * Note: data MUST NOT contain any information beyond the most significant \p numBits bits
	 */
	void appendBits(uint8_t numBits, uint16_t data);

	/**
	 * Appends the remaining bits to complete a byte, in case the appendBits() is the last call
	 * and the packet data field isn't integer multiple of bytes
	 *
	 * @note Actually we should append the bits so the total length of the packets is an integer
	 * multiple of the padding word size declared for the application process
	 * @todo (#244) Confirm that the overall packet size is an integer multiple of the padding word size
	 * declared for every application process
	 * @todo (#245) check if we need to define the spare field for the telemetry and telecommand
	 * secondary headers
	 * @return false if the telemetry counter cannot be allocated. Do not release the message in that case.
	 */
	bool finalize();

	/**
	 * Appends 1 byte to the message
	 */
	void appendByte(uint8_t value);

	/**
	 * Appends 2 bytes to the message
	 */
	void appendHalfword(uint16_t value);

	/**
	 * Replaces a 16-bit field without changing the message length.
	 * @param position Byte position of the first byte of the field
	 * @param value New value in host byte order
	 */
	void setHalfword(uint16_t position, uint16_t value);

	/**
	 * Appends 4 bytes to the message
	 */
	void appendWord(uint32_t value);

	/**
	 * Appends any CUC timestamp to the message, including the header.
	 */
	template <class Ts>
	void appendCUCTimeStamp(const Ts& timestamp) {
		etl::array<uint8_t, Time::CUCTimestampMaximumSize> text = timestamp.formatAsCUC();

		appendString(String<Time::CUCTimestampMaximumSize>(text.data(), text.size()));
	}

	/**
	 * Appends a default timestamp object to the message, without the header
	 */
	void appendDefaultCUCTimeStamp(const Time::DefaultCUC& timestamp) {
		static_assert(std::is_same_v<uint32_t, decltype(timestamp.formatAsBytes())>, "The conan-profile timestamp should be 4 bytes");
		appendUint32(timestamp.formatAsBytes());
	}

	/**
	 * Appends a number of bytes to the message
	 *
	 * Note that this doesn't append the number of bytes that the string contains. For this, you
	 * need to use a function like Message::appendOctetString(), or have specified the size of the
	 * string beforehand. Note that the standard does not support null-terminated strings.
	 *
	 * This does not append the full size of the string, just its current size. Use
	 * Message::appendFixedString() to have a constant number of characters added.
	 *
	 * @param string The string to insert
	 */
	void appendString(const etl::istring& string);

	/**
	 * Appends a number of bytes to the message
	 *
	 * Note that this doesn't append the number of bytes that the string contains. For this, you
	 * need to use a function like Message::appendOctetString(), or have specified the size of the
	 * string beforehand. Note that the standard does not support null-terminated strings.
	 *
	 * The number of bytes appended is equal to \p SIZE. To append variable-sized parameters, use
	 * Message::appendString() instead. Missing bytes are padded with zeros, until the length of SIZE
	 * is reached.
	 *
	 * @param string The string to insert
	 */
	void appendFixedString(const etl::istring& string);

	/**
	 * Reads the next \p numBits bits from the the message in a big-endian format
	 * @param numBits
	 * @return A maximum number of 16 bits is returned (in big-endian format)
	 */
	uint16_t readBits(uint8_t numBits);

	/**
	 * Reads the next 1 byte from the message
	 */
	uint8_t readByte();

	/**
	 * Reads the next 2 bytes from the message
	 */
	uint16_t readHalfword();

	/**
	 * Reads the next 4 bytes from the message
	 */
	uint32_t readWord();

	/**
	 * Reads the next \p size bytes from the message, and stores them into the allocated \p string
	 *
	 * NOTE: We assume that \p string is already allocated, and its size is at least
	 * ECSSMaxStringSize. This function does NOT place a \0 at the end of the created string.
	 */
	void readString(char* string, uint16_t size);

	/**
	 * Reads the next \p size bytes from the message, and stores them into the allocated \p string
	 *
	 * NOTE: We assume that \p string is already allocated, and its size is at least
	 * ECSSMaxStringSize. This function does NOT place a \0 at the end of the created string
	 * @todo (#246) Is uint16_t size too much or not enough? It has to be defined
	 */
	void readString(uint8_t* string, uint16_t size);

	/**
	 * Reads the next \p Size bytes from the message and returns them as a fixed-size string.
	 *
	 * If fewer than \p Size bytes of the received data are left, it reports a MessageTooShort error, returns an empty
	 * string and leaves the read position unchanged.
	 */
	template <size_t Size>
	String<Size> readFixedString() {
		if (not checkAvailableBytes(Size)) {
			return String<Size>("");
		}

		const String<Size> FixedString(data.begin() + readPosition, Size);

		readPosition += Size;
		return FixedString;
	}

	/**
	 * Reads the next \p size bytes from the message, and stores them into the allocated \p string
	 *
	 * NOTE: We assume that \p string is already allocated, and its size is at least
	 * ECSSMaxStringSize + 1. This function DOES place a \0 at the end of the created string,
	 * meaning that \p string should contain 1 more byte than the string stored in the message.
	 */
	void readCString(char* string, uint16_t size);

	Message(ServiceTypeNum serviceType, MessageTypeNum messageType, PacketType packetType, ApplicationProcessId applicationId, ApplicationProcessUserId applicationUserId);
	Message(ServiceTypeNum serviceType, MessageTypeNum messageType, PacketType packetType, ApplicationProcessId applicationId);
	Message(ServiceTypeNum serviceType, MessageTypeNum messageType, PacketType packetType);

	/**
	 * Adds a single-byte boolean value to the end of the message
	 *
	 * PTC = 1, PFC = 0
	 */
	void appendBoolean(bool value) {
		return appendByte(static_cast<uint8_t>(value));
	}

	/**
	 * Adds an enumerated parameter consisting of an arbitrary number of bits to the end of the
	 * message
	 *
	 * PTC = 2, PFC = \p bits
	 */
	void appendEnumerated(uint8_t bits, uint32_t value) {
		return appendBits(bits, value);
	}

	/**
	 * Adds an enumerated parameter consisting of 1 byte to the end of the message
	 *
	 * PTC = 2, PFC = 8
	 */
	void appendEnum8(uint8_t value) {
		return appendByte(value);
	};

	/**
	 * Adds an enumerated parameter consisting of 2 bytes to the end of the message
	 *
	 * PTC = 2, PFC = 16
	 */
	void appendEnum16(uint16_t value) {
		return appendHalfword(value);
	}

	/**
	 * Adds an enumerated parameter consisting of 4 bytes to the end of the message
	 *
	 * PTC = 2, PFC = 32
	 */
	void appendEnum32(uint32_t value) {
		return appendWord(value);
	}

	/**
	 * Adds a 1 byte unsigned integer to the end of the message
	 *
	 * PTC = 3, PFC = 4
	 */
	void appendUint8(uint8_t value) {
		return appendByte(value);
	}

	/**
	 * Adds a 2 byte unsigned integer to the end of the message
	 *
	 * PTC = 3, PFC = 8
	 */
	void appendUint16(uint16_t value) {
		return appendHalfword(value);
	}

	/**
	 * Adds a 4 byte unsigned integer to the end of the message
	 *
	 * PTC = 3, PFC = 14
	 */
	void appendUint32(uint32_t value) {
		return appendWord(value);
	}

	/**
	 * Adds an 8 byte unsigned integer to the end of the message
	 *
	 * PTC = 3, PFC = 16
	 */
	void appendUint64(uint64_t value) {
		appendWord(static_cast<uint32_t>(value >> 32)); // NOLINT(cppcoreguidelines-avoid-magic-numbers)
		appendWord(static_cast<uint32_t>(value));
	}

	/**
	 * Adds a 1 byte signed integer to the end of the message
	 *
	 * PTC = 4, PFC = 4
	 */
	void appendSint8(int8_t value) {
		return appendByte(reinterpret_cast<uint8_t&>(value));
	}

	/**
	 * Adds a 2 byte signed integer to the end of the message
	 *
	 * PTC = 4, PFC = 8
	 */
	void appendSint16(int16_t value) {
		return appendHalfword(reinterpret_cast<uint16_t&>(value));
	}

	/**
	 * Adds a 4 byte signed integer to the end of the message
	 *
	 * PTC = 4, PFC = 14
	 */
	void appendSint32(int32_t value) {
		return appendWord(reinterpret_cast<uint32_t&>(value));
	}


	/**
	 * Adds a 8 byte signed integer to the end of the message
	 *
	 * PTC = 4, PFC = 16
	 */
	void appendSint64(int64_t value) {
		return appendUint64(reinterpret_cast<uint64_t&>(value));
	}

	/**
	 * Adds an 8 byte time Offset to the message
	 */
	void appendRelativeTime(Time::RelativeTime value) {
		return appendSint64(value);
	}

	/**
	 * Adds a 4-byte single-precision floating point number to the end of the message
	 *
	 * PTC = 5, PFC = 1
	 */
	void appendFloat(float value) {
		static_assert(sizeof(uint32_t) == sizeof(value), "Floating point numbers must be 32 bits long");

		return appendWord(etl::bit_cast<uint32_t>(value));
	}

	/**
	 * Adds a double to the end of the message
	 */
	void appendDouble(double value) {
		static_assert(sizeof(uint64_t) == sizeof(value), "Double numbers must be 64 bits long");

		return appendUint64(etl::bit_cast<uint64_t>(value));
	}

	/**
	 * Adds a N-byte string to the end of the message
	 *
	 *
	 * PTC = 7, PFC = 0
	 */
	void appendOctetString(const etl::istring& string);

	/**
	 * Appends the octet-string length and reserves space for its bytes. Fill the returned span before sending.
	 * @return The payload span, or an empty span if the field does not fit.
	 */
	[[nodiscard]] etl::span<uint8_t> reserveOctetString(size_t length);

	/**
	 * Helper function to be used by the Event Report Service 
	 * to append auxiliary event data to an Event Report
	 */
        inline void appendEventData(const String<ECSSEventDataAuxiliaryMaxSize>& data) {
            appendFixedString(data);
        }

	/**
	 * Generic function to append any type of data to the message. The amount of bytes appended is equal to the size of
	 * the @ref T value.
	 *
	 * The data is appended on the current write position (deduced by @ref dataSize)
	 *
	 * Calling this or any of the other `append...` functions for equivalent types is exactly the same.
	 *
	 * @tparam T The type of the value to be appended
	 * @return The value to append
	 */
	template <typename T>
	void append(const T& value);

	/**
	 * Adds a nested TC or TM Message within the current Message
	 *
	 * As a design decision, nested TC & TM Messages always have a fixed width, specified in \ref ECSSDefinitions. This
	 * reduces the uncertainty and complexity of having to parse the nested Message itself to see how long it is, at
	 * the cost of more data to be transmitted.
	 * @param message The message to append
	 * @param size The fixed number of bytes that the message will take up. The empty last bytes are padded with 0s.
	 */
	void appendMessage(const Message& message, uint16_t size);

	/**
	 * Fetches a single-byte boolean value from the current position in the message
	 *
	 * PTC = 1, PFC = 0
	 */
	bool readBoolean() {
		return static_cast<bool>(readByte());
	}

	/**
	 * Fetches an enumerated parameter consisting of an arbitrary number of bits from the current
	 * position in the message
	 *
	 * PTC = 2, PFC = \p bits
	 */
	uint32_t readEnumerated(uint8_t bits) {
		return readBits(bits);
	}

	/**
	 * Fetches an enumerated parameter consisting of 1 byte from the current position in the message
	 *
	 * PTC = 2, PFC = 8
	 */
	uint8_t readEnum8() {
		return readByte();
	}

	/**
	 * Fetches an enumerated parameter consisting of 2 bytes from the current position in the
	 * message
	 *
	 * PTC = 2, PFC = 16
	 */
	uint16_t readEnum16() {
		return readHalfword();
	}

	/**
	 * Fetches an enumerated parameter consisting of 4 bytes from the current position in the
	 * message
	 *
	 * PTC = 2, PFC = 32
	 */
	uint32_t readEnum32() {
		return readWord();
	}

	/**
	 * Fetches an 1-byte unsigned integer from the current position in the message
	 *
	 * PTC = 3, PFC = 4
	 */
	uint8_t readUint8() {
		return readByte();
	}

	/**
	 * Fetches a 2-byte unsigned integer from the current position in the message
	 *
	 * PTC = 3, PFC = 8
	 */
	uint16_t readUint16() {
		return readHalfword();
	}

	/**
	 * Fetches a 4-byte unsigned integer from the current position in the message
	 *
	 * PTC = 3, PFC = 14
	 */
	uint32_t readUint32() {
		return readWord();
	}

	/**
	 * Fetches an 8-byte unsigned integer from the current position in the message
	 *
	 * PTC = 3, PFC = 16
	 */
	uint64_t readUint64() {
		return (static_cast<uint64_t>(readWord()) << 32) | static_cast<uint64_t>(readWord()); // NOLINT(cppcoreguidelines-avoid-magic-numbers)
	}

	/**
	 * Fetches an 1-byte signed integer from the current position in the message
	 *
	 * PTC = 4, PFC = 4
	 */
	int8_t readSint8() {
		uint8_t value = readByte();
		return reinterpret_cast<int8_t&>(value);
	}

	/**
	 * Fetches a 2-byte unsigned integer from the current position in the message
	 *
	 * PTC = 4, PFC = 8
	 */
	int16_t readSint16() {
		uint16_t value = readHalfword();
		return reinterpret_cast<int16_t&>(value);
	}

	/**
	 * Fetches a 4-byte unsigned integer from the current position in the message
	 *
	 * PTC = 4, PFC = 14
	 */
	int32_t readSint32() {
		uint32_t value = readWord();
		return reinterpret_cast<int32_t&>(value);
	}

	/**
	 * Fetches a 4-byte unsigned integer from the current position in the message
	 *
	 * PTC = 4, PFC = 14
	 */
	int64_t readSint64() {
		uint64_t value = readUint64();
		return reinterpret_cast<int64_t&>(value);
	}

	/**
	 * Fetches an 8 byte time Offset from the current position in the message
	 */
	Time::RelativeTime readRelativeTime() {
		return readSint64();
	};

	/**
	 * Fetches an 4-byte single-precision floating point number from the current position in the
	 * message
	 *
	 * @todo (#247) Check if endianness matters for this
	 *
	 * PTC = 5, PFC = 1
	 */
	float readFloat() {
		static_assert(sizeof(uint32_t) == sizeof(float), "Floating point numbers must be 32 bits long");

		return etl::bit_cast<float>(readWord());
	}

	double readDouble() {
		static_assert(sizeof(uint64_t) == sizeof(double), "Double numbers must be 64 bits long");

		return etl::bit_cast<double>(readUint64());
	}

	/**
	 * Fetches a timestamp in a custom CUC format consisting of 4 bytes from the current position in the message
	 */
	Time::DefaultCUC readDefaultCUCTimeStamp() {
		auto time = readUint32();
		const std::chrono::duration<uint32_t, Time::DefaultCUC::Ratio> duration(time);

		return Time::DefaultCUC(duration);
	}

	/**
	 * Fetches a N-byte string from the current position in the message
	 *
	 * In the current implementation we assume that a preallocated array of sufficient size
	 * is provided as the argument. This does NOT append a trailing `\0` to \p byteString.
	 * @todo (#248) Specify if the provided array size is too small or too large
	 *
	 * PTC = 7, PFC = 0
	 */
	uint16_t readOctetString(uint8_t* byteString) {
		uint16_t const size = readUint16(); // Get the data length from the message
		readString(byteString, size);       // Read the string data

		return size; // Return the string size
	}

	/**
	 * Reads an octet string into @p string. Reports @p lengthError if the string exceeds its capacity.
	 * @return True if the entire field was read
	 */
	bool readOctetString(etl::istring& string, ErrorHandler::AcceptanceErrorType lengthError = ErrorHandler::StringTooShort);

	/**
	 * Checks that @p size bytes remain at the current read position without advancing it.
	 * Reports MessageTooShort if the field does not fit in the message.
	 */
	[[nodiscard]] bool checkAvailableBytes(size_t size) const;

	/**
	 * Reads a length-prefixed octet string without copying its bytes.
	 * @param maximumLength The maximum number of bytes the caller accepts
	 * @param lengthError The acceptance error for a field that exceeds @p maximumLength
	 * @return A view into this message, including a valid empty string, or etl::nullopt on failed acceptance
	 */
	[[nodiscard]] etl::optional<etl::span<const uint8_t>> readOctetStringView(
	    size_t maximumLength = std::numeric_limits<uint16_t>::max(),
	    ErrorHandler::AcceptanceErrorType lengthError = ErrorHandler::StringTooShort);

	/**
	 * Generic function to read any type of data from the message. The amount of bytes read is equal to the size of
	 * the @ref T value.
	 *
	 * After the data is read, the message pointer @ref readPosition moves forward so that the next amount of data
	 * can be read.
	 *
	 * Calling this or any of the other `read...` functions for equivalent types is exactly the same.
	 *
	 * @tparam T The type to be read
	 * @return The value that has been read from the string
	 */
	template <typename T>
	T read();

	/**
	 * @brief Skip read bytes in the read string
	 * @details Skips the provided number of bytes, by incrementing the readPosition and this is
	 * done to avoid accessing the `readPosition` variable directly
	 * @param numberOfBytes The number of bytes to be skipped
	 */
	void skipBytes(uint16_t numberOfBytes) {
		readPosition += numberOfBytes;
	}

	/**
	 * Reset the message reading status, and start reading data from it again
	 */
	void resetRead();

	/**
	 * Compare the message type to an expected one. An unexpected message type will throw an
	 * OtherMessageType error.
	 *
	 * @return True if the message is of correct type, false if not
	 */
	bool assertType(Message::PacketType expectedPacketType, uint8_t expectedServiceType, uint8_t expectedMessageType) const {
		bool status = true;

		if ((packetType != expectedPacketType) || (serviceType != expectedServiceType) ||
		    (messageType != expectedMessageType)) {
			ErrorHandler::reportInternalError(ErrorHandler::OtherMessageType);
			status = false;
		}

		return status;
	}

	/**
	 * Alias for Message::assertType(Message::TC, \p expectedServiceType, \p
	 * expectedMessageType)
	 */
	bool assertTC(uint8_t expectedServiceType, uint8_t expectedMessageType) const {
		return assertType(TC, expectedServiceType, expectedMessageType);
	}

	/**
	 * Alias for Message::assertType(Message::TM, \p expectedServiceType, \p
	 * expectedMessageType)
	 */
	bool assertTM(uint8_t expectedServiceType, uint8_t expectedMessageType) const {
		return assertType(TM, expectedServiceType, expectedMessageType);
	}

	/**
	 * Check if @p flag is set in the @ref acknowledgementFlags of a TC
	 */
	bool hasAcknowledgementFlag(AcknowledgementFlag flag) const {
		return (acknowledgementFlags & flag) != 0;
	}
};

template <>
inline void Message::append(const uint8_t& value) {
	appendUint8(value);
}
template <>
inline void Message::append(const uint16_t& value) {
	appendUint16(value);
}
template <>
inline void Message::append(const uint32_t& value) {
	appendUint32(value);
}
template <>
inline void Message::append(const uint64_t& value) {
	appendUint64(value);
}

template <>
inline void Message::append(const int8_t& value) {
	appendSint8(value);
}
template <>
inline void Message::append(const int16_t& value) {
	appendSint16(value);
}
template <>
inline void Message::append(const int32_t& value) {
	appendSint32(value);
}

template <>
inline void Message::append(const bool& value) {
	appendBoolean(value);
}
template <>
inline void Message::append(const char& value) {
	appendByte(value);
}
template <>
inline void Message::append(const float& value) {
	appendFloat(value);
}
template <>
inline void Message::append(const double& value) {
	appendDouble(value);
}
template <>
inline void Message::append(const Time::DefaultCUC& value) {
	appendDefaultCUCTimeStamp(value);
}
template <>
inline void Message::append(const Time::RelativeTime& value) {
	appendRelativeTime(value);
}

/**
 * Appends an ETL string to the message. ETL strings are handled as ECSS octet strings, meaning that the string size
 * is appended as a byte before the string itself. To append other string sequences, see the Message::appendString()
 * functions
 */
template <>
inline void Message::append(const etl::istring& value) {
	appendOctetString(value);
}
template <typename T>
inline void Message::append(const T& value) {
	append(std::underlying_type_t<T>(value)); //cppcheck-suppress misra-c2012-17.2
}
template <typename T>
inline T Message::read() {
	return static_cast<T>(read<std::underlying_type_t<T>>());
}
template <>
inline uint8_t Message::read() {
	return readUint8();
}
template <>
inline uint16_t Message::read() {
	return readUint16();
}
template <>
inline uint32_t Message::read() {
	return readUint32();
}
template <>
inline uint64_t Message::read() {
	return readUint64();
}

template <>
inline int8_t Message::read() {
	return readSint8();
}
template <>
inline int16_t Message::read() {
	return readSint16();
}
template <>
inline int32_t Message::read() {
	return readSint32();
}

template <>
inline bool Message::read<bool>() {
	return readBoolean();
}

template <>
inline float Message::read() {
	return readFloat();
}

template <>
inline double Message::read() {
	return readDouble();
}
template <>
inline Time::DefaultCUC Message::read() {
	return readDefaultCUCTimeStamp();
}
template <>
inline Time::RelativeTime Message::read() {
	return readRelativeTime();
}

#endif // ECSS_SERVICES_PACKET_H
