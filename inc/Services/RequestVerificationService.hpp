#ifndef ECSS_SERVICES_REQUESTVERIFICATIONSERVICE_HPP
#define ECSS_SERVICES_REQUESTVERIFICATIONSERVICE_HPP

#include <etl/span.h>
#include "ECSS_Definitions.hpp"
#include "ErrorHandler.hpp"
#include "Message.hpp"
#include "Service.hpp"

/**
 * Implementation of the ST[01] request verification service
 *
 * Note:For the time being, the cause(routing, acceptance, execution), that functions of ST[01]
 * should be called, hasn't been implemented yet. In main.cpp there are some random calls with
 * dummy values.
 *
 * @todo (#224) Investigate auxiliary data for failed execution and routing reports.
 *
 * @ingroup Services
 */
class RequestVerificationService : public Service {
public:
	inline static constexpr ServiceTypeNum ServiceType = 1;

	enum MessageType : uint8_t {
		SuccessfulAcceptanceReport = 1,
		FailedAcceptanceReport = 2,
		SuccessfulStartOfExecution = 3,
		FailedStartOfExecution = 4,
		SuccessfulProgressOfExecution = 5,
		FailedProgressOfExecution = 6,
		SuccessfulCompletionOfExecution = 7,
		FailedCompletionOfExecution = 8,
		FailedRoutingReport = 10,
	};
	/**
	 * MemoryDataLength of bits that represent the CCSDS packet version
	 */
	inline static constexpr uint8_t CCSDSPacketVersionBits = 3;
	/**
	 * MemoryDataLength of bits that represent the packet type
	 */
	inline static constexpr uint8_t PacketTypeBits = 1;
	/**
	 * MemoryDataLength of bits that represent the secondary header flag
	 */
	inline static constexpr uint8_t SecondaryHeaderFlagBits = 1 ;
	/**
	 * MemoryDataLength of bits that represent the application id
	 */
	inline static constexpr uint8_t ApplicationIdBits = 11;
	/**
	 * MemoryDataLength of bits that represent the ECSS sequence flags
	 */
	inline static constexpr uint8_t ECSSSequenceFlagsBits = 2;
	/**
	 * MemoryDataLength of bits that represent the packet sequence count
	 */
	inline static constexpr uint8_t PacketSequenceCountBits = 14;
	/**
	 * The second header flag
	 */
	inline static constexpr uint8_t SecondaryHeaderFlag = 1;

	RequestVerificationService() {
		serviceType = ServiceType;
	}

	/**
	 * TM[1,1] successful acceptance verification report
	 *
	 * Send the report if the request has the @ref Message::AcknowledgeAcceptance flag (6.1.4.2d).
	 *
	 * @param request Contains the necessary data to send the report.
	 * The data is actually some data members of Message that contain the basic info
	 * of the telecommand packet that accepted successfully
	 */
	void successAcceptanceVerification(const Message& request);

	/**
	 * Send a TM[1,2] failed acceptance verification report (ECSS Figure 8-2).
	 * If the data exceeds the remaining space, log MessageTooLarge and omit the data.
	 *
	 * @param request The rejected request
	 * @param errorCode The acceptance failure code
	 * @param auxiliaryData Optional bytes to append without a length field
	 */
	void failAcceptanceVerification(const Message& request, ErrorHandler::AcceptanceErrorType errorCode,
	                                const etl::span<const uint8_t>& auxiliaryData = {});

	/**
	 * TM[1,3] successful start of execution verification report
	 *
	 * Send the report if the request has the @ref Message::AcknowledgeStart flag (6.1.5.1.1b).
	 *
	 * @param request Contains the necessary data to send the report.
	 * The data is actually some data members of Message that contain the basic info
	 * of the telecommand packet that its start of execution is successful
	 */
	void successStartExecutionVerification(const Message& request);

	/**
	 * TM[1,4] failed start of execution verification report
	 *
	 * @param request Contains the necessary data to send the report.
	 * The data is actually some data members of Message that contain the basic info
	 * of the telecommand packet that its start of execution has failed
	 * @param errorCode The cause of creating this type of report
	 */
	void failStartExecutionVerification(const Message& request, ErrorHandler::ExecutionStartErrorType errorCode);

	/**
	 * TM[1,5] successful progress of execution verification report
	 *
	 * Send the report if the request has the @ref Message::AcknowledgeProgress flag (6.1.5.2.1b).
	 *
	 * @param request Contains the necessary data to send the report.
	 * The data is actually some data members of Message that contain the basic info
	 * of the telecommand packet that its progress of execution is successful
	 * @param stepID If the execution of a request is a long process, then we can divide
	 * the process into steps. Each step goes with its own definition, the stepID.
	 * @todo (#225) Each value,that the stepID is assigned, should be documented.
	 * @todo (#226) error handling for undocumented assigned values to stepID
	 */
	void successProgressExecutionVerification(const Message& request, StepId stepID);

	/**
	 * TM[1,6] failed progress of execution verification report
	 *
	 * @param request Contains the necessary data to send the report.
	 * The data is actually some data members of Message that contain the basic info
	 * of the telecommand packet that its progress of execution has failed
	 * @param errorCode The cause of creating this type of report
	 * @param stepID If the execution of a request is a long process, then we can divide
	 * the process into steps. Each step goes with its own definition, the stepID.
	 * @todo (#225) Each value,that the stepID is assigned, should be documented.
	 * @todo (#226) error handling for undocumented assigned values to stepID
	 */
	void failProgressExecutionVerification(const Message& request, ErrorHandler::ExecutionProgressErrorType errorCode,
	                                       StepId stepID);

	/**
	 * TM[1,7] successful completion of execution verification report
	 *
	 * Send the report if the request has the @ref Message::AcknowledgeCompletion flag (6.1.5.3.1b).
	 *
	 * @param request Contains the necessary data to send the report.
	 * The data is actually data members of Message that contain the basic info of the
	 * telecommand packet that executed completely and successfully
	 */
	void successCompletionExecutionVerification(const Message& request);

	/**
	 * TM[1,8] failed completion of execution verification report
	 *
	 * @param request Contains the necessary data to send the report.
	 * The data is actually some data members of Message that contain the basic info of the
	 * telecommand packet that failed to be executed completely
	 * @param errorCode The cause of creating this type of report
	 */
	void failCompletionExecutionVerification(const Message& request,
	                                         ErrorHandler::ExecutionCompletionErrorType errorCode);

	/**
	 * TM[1,10] failed routing verification report
	 *
	 * @param request Contains the necessary data to send the report.
	 * The data is actually some data members of Message that contain the basic info of the
	 * telecommand packet that failed the routing
	 * @param errorCode The cause of creating this type of report
 	 */
	void failRoutingVerification(const Message& request, ErrorHandler::RoutingErrorType errorCode);


	/**
	 * Helper function to append the bits on the report message.
	 *
	 * @param request Contains the necessary data to send the report.
	 * The data is actually some data members of Message that contain the basic info of the
	 * telecommand packet that failed the routing.
	 * @param report Contains the appended bits to be stored
	 */
	void assembleReportMessage(const Message& request, Message& report);

private:
	/**
	 * Send a verification failure with only the request identifier and error code.
	 */
	void sendFailureReport(const Message& request, MessageType type, ErrorCode errorCode);
};
#endif // ECSS_SERVICES_REQUESTVERIFICATIONSERVICE_HPP
