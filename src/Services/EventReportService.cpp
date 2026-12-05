#include "ECSS_Configuration.hpp"

#ifdef SERVICE_EVENTREPORT

#include <Services/EventReportService.hpp>
#include "ErrorHandler.hpp"
#include "Message.hpp"
#include "ServicePool.hpp"

bool EventReportService::validateParameters(Event eventID) {
	if (static_cast<EventDefinitionId>(eventID) > NumberOfEvents || static_cast<EventDefinitionId>(eventID) == 0) {
		ErrorHandler::reportInternalError(ErrorHandler::InternalErrorType::InvalidEventID);
		return false;
	}
	return true;
}

bool EventReportService::isValid(EventDefinitionId eventID) {
	return 0 <  eventID && eventID <= NumberOfEvents;
}

bool EventReportService::isNumberOfEventsValid(uint16_t tcNumberOfEvents) {
	if (tcNumberOfEvents > NumberOfEvents) {
		//Add ST[01] handling
		ErrorHandler::reportInternalError(ErrorHandler::InternalErrorType::LengthExceedsNumberOfEvents);
		return false;
	}
	return true;
}


void EventReportService::informativeEventReport(Event eventID, const String<ECSSEventDataAuxiliaryMaxSize>& data) {
	if (!validateParameters(eventID)) {
		//Add ST[01] handling
		return;
	}
	if (enabledEvents[static_cast<EventDefinitionId>(eventID)]) {
		Message report = createTM(EventReportService::MessageType::InformativeEventReport);
		report.append<EventDefinitionId>(eventID);
		report.appendEventData(data);

		#ifdef SERVICE_EVENTACTION
		Services.eventAction.executeAction(eventID);
		#endif

		handleMessage(report);
	}
}

void EventReportService::lowSeverityAnomalyReport(Event eventID, const String<ECSSEventDataAuxiliaryMaxSize>& data) {
	if (!validateParameters(eventID)) {
		//Add ST[01] handling
		return;
	}
	lowSeverityEventCount++;
	if (enabledEvents[static_cast<EventDefinitionId>(eventID)]) {
		lowSeverityReportCount++;
		Message report = createTM(EventReportService::MessageType::LowSeverityAnomalyReport);
		report.append<EventDefinitionId>(eventID);
		report.appendEventData(data);
		lastLowSeverityReportID = static_cast<EventDefinitionId>(eventID);

		#ifdef SERVICE_EVENTACTION
		Services.eventAction.executeAction(eventID);
		#endif

		handleMessage(report);
	}
}

void EventReportService::mediumSeverityAnomalyReport(Event eventID, const String<ECSSEventDataAuxiliaryMaxSize>& data) {
	if (!validateParameters(eventID)) {
		//Add ST[01] handling
		return;
	}
	mediumSeverityEventCount++;
	if (enabledEvents[static_cast<EventDefinitionId>(eventID)]) {
		mediumSeverityReportCount++;
		Message report = createTM(EventReportService::MessageType::MediumSeverityAnomalyReport);
		report.append<EventDefinitionId>(eventID);
		report.appendEventData(data);
		lastMediumSeverityReportID = static_cast<EventDefinitionId>(eventID);

		#ifdef SERVICE_EVENTACTION
		Services.eventAction.executeAction(eventID);
		#endif

		handleMessage(report);
	}
}

void EventReportService::highSeverityAnomalyReport(Event eventID, const String<ECSSEventDataAuxiliaryMaxSize>& data) {
	if (!validateParameters(eventID)) {
		//Add ST[01] handling
		return;
	}
	highSeverityEventCount++;
	if (enabledEvents[static_cast<EventDefinitionId>(eventID)]) {
		highSeverityReportCount++;
		Message report = createTM(EventReportService::MessageType::HighSeverityAnomalyReport);
		report.append<EventDefinitionId>(eventID);
		report.appendEventData(data);
		lastHighSeverityReportID = static_cast<EventDefinitionId>(eventID);

		#ifdef SERVICE_EVENTACTION
		Services.eventAction.executeAction(eventID);
		#endif

		handleMessage(report);
	}
}

void EventReportService::enableReportGeneration(Message& message) {
	if (!message.assertTC(ServiceType, MessageType::EnableReportGenerationOfEvents)) {
		return;
	}

	uint16_t const tcNumberOfEvents = message.readUint16();
	if (not isNumberOfEventsValid(tcNumberOfEvents)) {
		return;
	}
	for (uint16_t i = 0; i < tcNumberOfEvents; i++) {
		const auto eventID = message.read<EventDefinitionId>();
		if (!isValid(eventID)) {
			ErrorHandler::reportError(message, ErrorHandler::UnknownEventDefinition);
			continue;
		}
		enabledEvents[eventID] = true;
	}
	disabledEventsCount = countDisabledEvents();
}

void EventReportService::disableReportGeneration(Message& message) {
	if (!message.assertTC(ServiceType, MessageType::DisableReportGenerationOfEvents)) {
		return;
	}

	uint16_t const tcNumberOfEvents = message.readUint16();
	if (not isNumberOfEventsValid(tcNumberOfEvents)) {
		return;
	}

	for (uint16_t i = 0; i < tcNumberOfEvents; i++) {
		const auto eventID = message.read<EventDefinitionId>();
		if (!isValid(eventID)) {
			ErrorHandler::reportError(message, ErrorHandler::UnknownEventDefinition);
			continue;
		}
		enabledEvents[eventID] = false;
	}
	disabledEventsCount = countDisabledEvents();
}

void EventReportService::requestListOfDisabledEvents(const Message& message) {
	if (!message.assertTC(ServiceType, MessageType::ReportListOfDisabledEvents)) {
		return;
	}
	listOfDisabledEventsReport();
}

void EventReportService::listOfDisabledEventsReport() {
	Message report = createTM(EventReportService::MessageType::DisabledListEventReport);

	report.appendHalfword(countDisabledEvents());
	for (size_t i = 1; i < enabledEvents.size(); i++) {
		if (not enabledEvents[i]) {
			report.append<EventDefinitionId>(i);
		}
	}

	handleMessage(report);
}

void EventReportService::raiseEvent(EventDefinitionId eventID, const String<ECSSEventDataAuxiliaryMaxSize>& data) {
	const auto event = static_cast<Event>(eventID);
	if (!validateParameters(event)) {
		return;
	}
	const EventReportSeverity severity = EventDefinitionSeverities[eventID - 1];

	switch (severity) {
		case EventReportSeverity::Informative:
			informativeEventReport(event, data);
			break;
		case EventReportSeverity::Low:
			lowSeverityAnomalyReport(event, data);
			break;
		case EventReportSeverity::Medium:
			mediumSeverityAnomalyReport(event, data);
			break;
		case EventReportSeverity::High: [[fallthrough]];
		default:
			highSeverityAnomalyReport(event, data);
			break;
	}
}


void EventReportService::execute(Message& message) {
	switch (message.messageType) {
		case EnableReportGenerationOfEvents: enableReportGeneration(message);
			break;
		case DisableReportGenerationOfEvents: disableReportGeneration(message);
			break;
		case ReportListOfDisabledEvents: requestListOfDisabledEvents(message);
			break;
		default: ErrorHandler::reportInternalError(ErrorHandler::OtherMessageType);
	}
}

#endif