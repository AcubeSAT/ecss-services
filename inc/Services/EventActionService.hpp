#ifndef ECSS_SERVICES_EVENTACTIONSERVICE_HPP
#define ECSS_SERVICES_EVENTACTIONSERVICE_HPP

#include "Helpers/CRCHelper.hpp"
#include "Service.hpp"
#include "Services/EventReportService.hpp"
#include "etl/String.hpp"
#include "etl/multimap.h"

/**
 * Implementation of ST[19] event-action Service
 *
 * ECSS 8.19 && 6.19
 *
 * @ingroup Services
 *
 * @note The application ID was decided to be abolished as an identifier of the event-action
 * definition
 * @attention Every event action definition ID should be different, regardless of the application ID
 */
class EventActionService : public Service {
private:
	/**
	 * Event-action function status
	 */
	bool eventActionFunctionStatus = false;

	/**
	 * Finds the size of the request of the TC[19,1] instruction at the read position of @p message, from the packet
	 * data length field of the request's primary header
	 *
	 * @return The size of the request, or 0 if the instruction runs past the end of @p message, in which case a
	 * @ref ErrorHandler::MessageTooShort error is reported
	 */
	static uint16_t instructionRequestSize(const Message& message);

	/**
	 * Checks whether the request of a TC[19,1] instruction, as a TC packet, can be held by an event-action definition
	 * and executed when it is released
	 */
	static bool isValidRequest(const uint8_t* request, uint16_t requestSize);

public:
	inline static constexpr ServiceTypeNum ServiceType = 19;

	static_assert(ECSSTCRequestStringSize >= (CCSDSPrimaryHeaderSize + ECSSSecondaryTCHeaderSize + (ECSSCRCIncluded ? CRCHelper::CRCField : 0U)),
	              "An event-action definition cannot hold a TC packet");

	enum MessageType : uint8_t {
		AddEventAction = 1,
		DeleteEventAction = 2,
		DeleteAllEventAction = 3,
		EnableEventAction = 4,
		DisableEventAction = 5,
		ReportStatusOfEachEventAction = 6,
		EventActionStatusReport = 7,
		EnableEventActionFunction = 8,
		DisableEventActionFunction = 9
	};

	struct EventActionDefinition {
		ApplicationProcessId applicationID = 0;
		inline static constexpr ApplicationProcessId MaxDefinitionID = 65535;
		EventDefinitionId eventDefinitionID = MaxDefinitionID;
		String<ECSSTCRequestStringSize> request = ""; ///< The request to release, as a TC packet
		bool enabled = false;

		EventActionDefinition(ApplicationProcessId applicationID, EventDefinitionId eventDefinitionID, const uint8_t* request, uint16_t requestSize);
	};

	friend EventReportService;

	etl::multimap<uint16_t, EventActionDefinition, ECSSEventActionStructMapSize>
	    eventActionDefinitionMap;

	EventActionService() : eventActionFunctionStatus(true) {
		serviceType = ServiceType;
	}

	/**
	 * TC[19,1] add event-action definitions
	 *
	 * Each instruction contains the system identifier of the event definition and the request to release as a full TC
	 * packet, as ECSS 8.19.2.1 specifies.
	 *
	 * The checks performed on the request of each instruction, as ECSS 6.19.8.1d requires, are:
	 * - the request is a TC packet that @ref MessageParser::parseNested accepts,
	 * - the request is addressed to @ref ApplicationId,
	 * - the request is at most @ref ECSSTCRequestStringSize bytes long,
	 * - @ref MessageParser::canExecute accepts the service type and message type of the request.
	 * If the request fails any of these checks, the instruction gets a @ref ErrorHandler::InstructionExecutionStartError,
	 * as ECSS 6.19.8.1f requires, and the request gets no report of its own. A request whose primary header or CRC fails
	 * is also logged as an internal error. An instruction that refers to an enabled event-action definition is rejected
	 * with an @ref ErrorHandler::EventActionEnabledError before its request is checked. If an instruction runs past the
	 * end of the TC[19,1], a single @ref ErrorHandler::MessageTooShort is issued and the rest of the TC[19,1] is not read.
	 */
	void addEventActionDefinitions(Message& message);

	/**
	 * TC[19,2] delete event-action definitions
	 */
	void deleteEventActionDefinitions(Message& message);

	/**
	 * TC[19,3] delete all event-action definitions
	 */
	void deleteAllEventActionDefinitions(const Message& message);

	/**
	 * TC[19,4] enable event-action definitions
	 */
	void enableEventActionDefinitions(Message& message);

	/**
	 * TC[19,5] disable event-action definitions
	 */
	void disableEventActionDefinitions(Message& message);

	/**
	 * TC[19,6] report the status of each event-action definition
	 */
	void requestEventActionDefinitionStatus(const Message& message);

	/**
	 * TM[19,7] event-action status report
	 */
	void eventActionStatusReport();

	/**
	 * TC[19,8] enable the event-action function
	 */
	void enableEventActionFunction(const Message& message);

	/**
	 * TC[19,9] disable the event-action function
	 */
	void disableEventActionFunction(const Message& message);

	/**
	 * Setter for event-action function status
	 */
	void setEventActionFunctionStatus(bool status) {
		eventActionFunctionStatus = status;
	}

	/**
	 * Getter for event-action function status
	 * @return eventActionFunctionStatus
	 */
	bool getEventActionFunctionStatus() const {
		return eventActionFunctionStatus;
	}

	/**
	 * Custom function that is called right after an event takes place, to initiate
	 * the execution of the action
	 */
	void executeAction(EventDefinitionId eventDefinitionID);

	/**
	 * It is responsible to call the suitable function that executes a telecommand packet. The source of that packet
	 * is the ground station.
	 *
	 * @note This function is called from the main execute() that is defined in the file MessageParser.hpp
	 * @param message Contains the necessary parameters to call the suitable subservice
	 */
	void execute(Message& message);
};

#endif // ECSS_SERVICES_EVENTACTIONSERVICE_HPP
