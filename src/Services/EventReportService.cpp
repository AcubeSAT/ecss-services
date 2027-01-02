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

EventReportService::ReportTime EventReportService::sendEventReport(MessageType type, EventDefinitionId eventID,
                                                                   const String<ECSSEventDataAuxiliaryMaxSize>& data) {
	Message report = createTM(type);
	report.append<EventDefinitionId>(eventID);
	report.appendEventData(data);

#ifdef SERVICE_EVENTACTION
	Services.eventAction.executeAction(eventID);
#endif

	if (not handleMessage(report)) {
		return etl::nullopt;
	}
	return report.timeTag;
}

void EventReportService::informativeEventReport(Event eventID, const String<ECSSEventDataAuxiliaryMaxSize>& data) {
	if (!validateParameters(eventID) || !enabledEvents.test(eventID)) {
		return;
	}
	if (const auto TimeTag = sendEventReport(MessageType::InformativeEventReport, eventID, data)) {
		lastInformativeReportTime = *TimeTag;
	}
}

void EventReportService::lowSeverityAnomalyReport(Event eventID, const String<ECSSEventDataAuxiliaryMaxSize>& data) {
	if (!validateParameters(eventID)) {
		return;
	}
	lowSeverityEventCount++;
	if (!enabledEvents.test(eventID)) {
		return;
	}
	if (const auto TimeTag = sendEventReport(MessageType::LowSeverityAnomalyReport, eventID, data)) {
		lowSeverityReportCount++;
		lastLowSeverityReportID = static_cast<EventDefinitionId>(eventID);
		lastLowSeverityReportTime = *TimeTag;
	}
}

void EventReportService::mediumSeverityAnomalyReport(Event eventID, const String<ECSSEventDataAuxiliaryMaxSize>& data) {
	if (!validateParameters(eventID)) {
		return;
	}
	mediumSeverityEventCount++;
	if (!enabledEvents.test(eventID)) {
		return;
	}
	if (const auto TimeTag = sendEventReport(MessageType::MediumSeverityAnomalyReport, eventID, data)) {
		mediumSeverityReportCount++;
		lastMediumSeverityReportID = static_cast<EventDefinitionId>(eventID);
		lastMediumSeverityReportTime = *TimeTag;
	}
}

void EventReportService::highSeverityAnomalyReport(Event eventID, const String<ECSSEventDataAuxiliaryMaxSize>& data) {
	if (!validateParameters(eventID)) {
		return;
	}
	highSeverityEventCount++;
	if (!enabledEvents.test(eventID)) {
		return;
	}
	if (const auto TimeTag = sendEventReport(MessageType::HighSeverityAnomalyReport, eventID, data)) {
		highSeverityReportCount++;
		lastHighSeverityReportID = static_cast<EventDefinitionId>(eventID);
		lastHighSeverityReportTime = *TimeTag;
	}
}

void EventReportService::enableReportGeneration(Message& message) {
	if (!message.assertTC(ServiceType, MessageType::EnableReportGenerationOfEvents)) {
		return;
	}
	setReportGeneration(message, true);
}

void EventReportService::disableReportGeneration(Message& message) {
	if (!message.assertTC(ServiceType, MessageType::DisableReportGenerationOfEvents)) {
		return;
	}
	setReportGeneration(message, false);
}

void EventReportService::setReportGeneration(Message& message, bool enabled) {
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
		enabledEvents.set(eventID, enabled);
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
	for (size_t i = 1; i <= NumberOfEvents; i++) {
		if (not enabledEvents.test(i)) {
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
