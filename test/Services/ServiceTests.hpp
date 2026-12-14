#ifndef ECSS_SERVICES_TESTS_SERVICES_SERVICETESTS_HPP
#define ECSS_SERVICES_TESTS_SERVICES_SERVICETESTS_HPP

#include <vector>
#include <limits>
#include <map>
#include <optional>
#include <string>
#include <Helpers/CRCHelper.hpp>
#include <Message.hpp>
#include <ServicePool.hpp>
#include <Services/RequestVerificationService.hpp>
#include <Time/UTCTimestamp.hpp>

/**
 * Supporting class for tests against ECSS services
 *
 * @todo(#278) See if members of this class can be made non-static
 */
class ServiceTests {
protected:
	/**
	 * The list of Messages that have been sent as a result of all the processing.
	 *
	 * Whenever a Message is sent from anywhere in the code, it is stored in this array. The
	 * testing code can fetch these Messages using the ServiceTests::get() method.
	 */
	static std::vector<Message> queuedMessages;

	/**
	 * The virtual channel of each message in queuedMessages that ST[15] retrieved from a packet store. Messages
	 * released in real time have none.
	 */
	inline static std::vector<std::optional<VirtualChannel>> queuedVirtualChannels;

	/**
	 * The list of Errors that the ErrorHandler caught.
	 *
	 * Whenever an Error is thrown anywhere in the code, it is collected in the thrownErrors
	 * array. Then, the user can tests whether or which types of errors were thrown, using
	 * the ServiceTests::hasNoErrors() and ServiceTests::thrownError() functions.
	 *
	 * A multimap with keys (ErrorHandler::ErrorSource, ErrorHandler::ErrorType) and values of `1`.
	 *
	 * @todo(#279) If errors get more complex, this should hold the complete error information
	 */
	static std::multimap<std::pair<ErrorHandler::ErrorSource, uint16_t>, bool> thrownErrors;

	/**
	 * Whether an error assertion function was called, indicating that we are expecting to see
	 * Errors thrown after this Message
	 */
	static bool expectingErrors;

	/**
	 * A timestamp during which most tests will assume to be executed
	 */
	inline static const UTCTimestamp DefaultTime = UTCTimestamp(2020, 4, 10, 10, 15, 0);

	/**
	 * The timestamp that tests assume during their execution; usually equal to DefaultTime,
	 * unless a test decides to move time forwards or backwards
	 */
	inline static UTCTimestamp fixedTime;

public:
	/**
	 * Disabled default constructor
	 */
	ServiceTests() = delete;

	static std::string lastLog;

	/**
	 * Get a message from the list of queued messages to send
	 * @param number The number of the message, starting from 0 in chronological order
	 */
	static Message& get(uint64_t number) {
		return queuedMessages.at(number);
	}

	/**
	 * Add a message to the queue of messages having been sent. A message that ST[15] retrieved from a packet store
	 * comes with the virtual channel it was released on.
	 */
	static void queue(const Message& message, std::optional<VirtualChannel> virtualChannel = std::nullopt) {
		queuedMessages.push_back(message);
		queuedVirtualChannels.push_back(virtualChannel);
	}

	/**
	 * Get the virtual channel of a queued message, which only messages retrieved from a packet store have
	 * @param number The number of the message, starting from 0 in chronological order
	 */
	static std::optional<VirtualChannel> getVirtualChannel(uint64_t number) {
		return queuedVirtualChannels.at(number);
	}

	/**
	 * Sets a mock time that will be returned by the UTCTimestamp class instead of the actual current time.
	 * This is useful for testing time-dependent behavior.
	 *
	 * @param time The mock time to set.
	 */
	static void setMockTime(const UTCTimestamp& time) {
		fixedTime = time;
	}

	/**
	 * Gets the mock time returned by the TimeGetter instead of the actual current time.
	 */
	static UTCTimestamp getMockTime() {
		return fixedTime;
	}

	/**
	 * Returns the full path that the services give to the file at @p hostPath, relative to the working directory
	 */
	static Filesystem::Path toFullPath(const std::string& hostPath) {
		return Filesystem::Path(("/" + hostPath).c_str());
	}

	/**
	 * Resets the mock time to the default time as set in TestPlatform.
	 * This is useful in testing scenarios where you want to ensure that the time is reset to a known value.
	 */
	static void resetMockTime() {
		fixedTime = DefaultTime;
	}

	/**
	 * Add one error to the list of occurred errors.
	 *
	 * @note This function will be called automatically by the ErrorHandler, and should not be
	 * used in tests.
	 *
	 * @param errorSource The source of the error.
	 * @param errorCode The integer code of the error, coming directly from one of the ErrorCode
	 * enumerations in ErrorHandler.
	 */
	static void addError(ErrorHandler::ErrorSource errorSource, uint16_t errorCode) {
		thrownErrors.emplace(std::make_pair(errorSource, errorCode), 1);
	}

	/**
	 * Counts the number of messages in the queue
	 */
	static uint64_t count() {
		return queuedMessages.size();
	}

	/**
	 * Checks that there is *exactly* one message in the list of queued messages
	 */
	static bool hasOneMessage() {
		return count() == 1;
	}

	static void resetErrors() {
		queuedMessages.clear();
		queuedVirtualChannels.clear();
		thrownErrors.clear();
		lastLog.clear();
		expectingErrors = false;
	}

	/**
	 * Reset the testing environment, starting from zero for all parameters
	 */
	static void reset() {
		resetErrors();
		resetMockTime();

		Services.reset();
	}

	/**
	 * Return whether an error assertion function was called, which means that we are expecting this
	 * request to contain errors
	 * @return
	 */
	static bool isExpectingErrors() {
		return expectingErrors;
	}

	/**
	 * Find if there are *no* thrown errors
	 * @return True if 0 errors were thrown after the message
	 * @todo(#280) Implement a way to run this assertion at the end of every test
	 */
	static bool hasNoErrors() {
		return thrownErrors.empty();
	}

	/**
	 * Find the number of thrown errors after the processing of this Message.
	 */
	static uint64_t countErrors() {
		expectingErrors = true;

		return thrownErrors.size();
	}

	/**
	 * Find if an error exists
	 * @tparam ErrorType An enumeration of ErrorHandler
	 * @param errorType The error code of the Error, corresponding to the correct type as
	 * specified in ErrorHandler
	 */
	template <typename ErrorType>
	static bool thrownError(ErrorType errorType) {
		ErrorHandler::ErrorSource errorSource = ErrorHandler::findErrorSource<ErrorType>();

		expectingErrors = true;

		return thrownErrors.find(std::make_pair(errorSource, errorType)) != thrownErrors.end();
	}
	/**
 	 * Find the number of times that an error exists
 	 * @tparam ErrorType An enumeration of ErrorHandler
 	 * @param errorType The error code of the Error, corresponding to the correct type as
 	 * specified in ErrorHandler
 	 */
	template <typename ErrorType>
	static int countThrownErrors(ErrorType errorType) {
		ErrorHandler::ErrorSource errorSource = ErrorHandler::findErrorSource<ErrorType>();

		expectingErrors = true;

		return thrownErrors.count(std::make_pair(errorSource, errorType));
	}

	/**
	 * Get the list of all thrown errors
	 */
	static std::vector<std::pair<ErrorHandler::ErrorSource, uint16_t>> getThrownErrors() {
		std::vector<std::pair<ErrorHandler::ErrorSource, uint16_t>> errors;

		for (auto error : thrownErrors) {
			errors.push_back(error.first);
		}

		return errors;
	}

	/**
	 * Checks the verification stage and error code of a failure report without auxiliary data.
	 */
	static bool isFailureReport(Message report, RequestVerificationService::MessageType type, ErrorCode error) {
		constexpr size_t RequestIdSize = sizeof(uint32_t);
		const size_t stepSize = (type == RequestVerificationService::FailedProgressOfExecution ? sizeof(StepId) : 0U);
		const size_t errorOffset = RequestIdSize + stepSize;
		if (report.packetType != Message::TM || report.serviceType != RequestVerificationService::ServiceType ||
		    report.messageType != type || report.dataSize != errorOffset + sizeof(ErrorCode)) {
			return false;
		}
		report.resetRead();
		report.skipBytes(errorOffset);
		return report.read<ErrorCode>() == error;
	}

	/**
	 * Checks that the request ID of the TM[1,x] verification report @p report identifies @p request
	 */
	static bool isVerificationReportOf(Message report, const Message& request) {
		return (report.serviceType == RequestVerificationService::ServiceType) and
		       (report.readEnumerated(RequestVerificationService::CCSDSPacketVersionBits) == CCSDSPacketVersion) and
		       (report.readEnumerated(RequestVerificationService::PacketTypeBits) == request.packetType) and
		       (report.readBits(RequestVerificationService::SecondaryHeaderFlagBits) == RequestVerificationService::SecondaryHeaderFlag) and
		       (report.readEnumerated(RequestVerificationService::ApplicationIdBits) == request.applicationId) and
		       (report.readEnumerated(RequestVerificationService::ECSSSequenceFlagsBits) == ECSSSequenceFlags) and
		       (report.readBits(RequestVerificationService::PacketSequenceCountBits) == request.packetSequenceCount);
	}

	/**
	 * Recalculates the CRC at the end of @p packet, for a test that changed a byte of the packet. It does nothing if
	 * packets have no CRC (@ref ECSSCRCIncluded).
	 */
	static void updateCRC(String<CCSDSMaxMessageSize>& packet) {
		if constexpr (ECSSCRCIncluded) {
			packet.resize(packet.size() - CRCHelper::CRCField);
			const uint16_t CRC = CRCHelper::calculateCRC(reinterpret_cast<const uint8_t*>(packet.data()), packet.size());
			packet.push_back(static_cast<char>(CRC >> std::numeric_limits<uint8_t>::digits));
			packet.push_back(static_cast<char>(CRC));
		}
	}
};

#endif
