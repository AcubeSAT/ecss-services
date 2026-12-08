#ifndef ECSS_SERVICES_EVENTACTIONSERVICE_HPP
#define ECSS_SERVICES_EVENTACTIONSERVICE_HPP

#include "ErrorHandler.hpp"
#include "Helpers/CRCHelper.hpp"
#include "Service.hpp"
#include "Services/EventReportService.hpp"
#include "etl/String.hpp"
#include "etl/multimap.h"
#include "etl/optional.h"
#include "etl/span.h"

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
	 * Checks that the TC[19,1] instructions from the read position of @p message end within its data. The size of
	 * each request is read from the packet data length field of its primary header.
	 *
	 * @return True if all @p numberOfInstructions instructions fit
	 */
	static bool canReadInstructions(const Message& message, uint32_t numberOfInstructions);

	/**
	 * Returns the error of the first check that the request of a TC[19,1] instruction fails, if any (ECSS 6.19.8.1d).
	 */
	static etl::optional<ErrorHandler::ExecutionStartErrorType> findRequestError(const etl::span<const uint8_t>& request);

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
		String<ECSSTCRequestStringSize> request = ""; ///< The TC packet to release
		bool enabled = false;

		EventActionDefinition(ApplicationProcessId applicationID, EventDefinitionId eventDefinitionID, const etl::span<const uint8_t>& request);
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
	 * The request of each instruction is a full TC packet (ECSS 8.19.2.1).
	 *
	 * The checks performed on the request of each instruction (ECSS 6.19.8.1d) are, in this order:
	 * - the request is at most @ref ECSSTCRequestStringSize bytes long,
	 * - the request is a TC packet that @ref MessageParser::parseNested accepts,
	 * - the request is addressed to @ref ApplicationId.
	 * An instruction for an enabled event-action definition is rejected before its request is checked.
	 * @throws ExecutionStartError For each instruction that it rejects (ECSS 6.19.8.1f): @ref
	 * ErrorHandler::EventActionEnabledError, @ref ErrorHandler::EventActionRequestTooLarge, @ref
	 * ErrorHandler::InvalidEventActionRequest, @ref ErrorHandler::EventActionRequestForOtherApplicationProcess or @ref
	 * ErrorHandler::EventActionDefinitionsMapIsFull.
	 * @throws AcceptanceError If the instructions run past the end of the TC[19,1], a single @ref
	 * ErrorHandler::MessageTooShort is issued and no event-action definition is added.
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
