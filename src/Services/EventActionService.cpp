#include "ECSS_Configuration.hpp"
#ifdef SERVICE_EVENTACTION

#include "Helpers/CRCHelper.hpp"
#include "Message.hpp"
#include "MessageParser.hpp"
#include "Services/EventActionService.hpp"

static_assert(ECSSTCRequestStringSize >= (CCSDSPrimaryHeaderSize + ECSSSecondaryTCHeaderSize + (ECSSCRCIncluded ? CRCHelper::CRCField : 0U)),
              "An event-action definition cannot hold a TC packet");

EventActionService::EventActionDefinition::EventActionDefinition(ApplicationProcessId applicationID, EventDefinitionId eventDefinitionID, const uint8_t* request, uint16_t requestSize)
    : applicationID(applicationID), eventDefinitionID(eventDefinitionID), request(request, requestSize) {}

void EventActionService::addEventActionDefinitions(Message& message) {
	if (!message.assertTC(ServiceType, MessageType::AddEventAction)) {
		return;
	}
	NumberOfEventActionDefinitions numberOfEventActionDefinitions = message.read<NumberOfEventActionDefinitions>();
	if (not ErrorHandler::assertRequest(canReadInstructions(message, numberOfEventActionDefinitions), message, ErrorHandler::MessageTooShort)) {
		return;
	}
	while (numberOfEventActionDefinitions-- != 0) {
		const ApplicationProcessId applicationID = message.read<ApplicationProcessId>();
		EventDefinitionId eventDefinitionID = message.read<EventDefinitionId>();
		const uint8_t* const RequestData = message.data.data() + message.readPosition;
		const auto RequestSize = static_cast<uint16_t>(MessageParser::readPacketSize(RequestData));
		message.skipBytes(RequestSize);

		const auto existingDefinition = eventActionDefinitionMap.find(eventDefinitionID);
		if ((existingDefinition != eventActionDefinitionMap.end()) && existingDefinition->second.enabled) {
			ErrorHandler::reportError(message, ErrorHandler::EventActionEnabledError);
			continue;
		}
		if (const auto RequestError = findRequestError(RequestData, RequestSize)) {
			ErrorHandler::reportError(message, *RequestError);
			continue;
		}
		if (existingDefinition != eventActionDefinitionMap.end()) {
			eventActionDefinitionMap.erase(existingDefinition);
		} else if (eventActionDefinitionMap.full()) {
			ErrorHandler::reportError(message, ErrorHandler::EventActionDefinitionsMapIsFull);
			continue;
		}
		eventActionDefinitionMap.insert({eventDefinitionID, EventActionDefinition(applicationID, eventDefinitionID, RequestData, RequestSize)});
	}
}

bool EventActionService::canReadInstructions(const Message& message, uint8_t numberOfInstructions) {
	uint32_t instructionPosition = message.readPosition;
	for (uint8_t instruction = 0; instruction < numberOfInstructions; instruction++) {
		const uint32_t RequestPosition = instructionPosition + sizeof(ApplicationProcessId) + sizeof(EventDefinitionId);
		if ((RequestPosition + CCSDSPrimaryHeaderSize) > message.dataSize) {
			return false;
		}
		instructionPosition = RequestPosition + MessageParser::readPacketSize(message.data.data() + RequestPosition);
	}
	return instructionPosition <= message.dataSize;
}

etl::optional<ErrorHandler::ExecutionStartErrorType> EventActionService::findRequestError(const uint8_t* request, uint16_t requestSize) {
	if (requestSize > ECSSTCRequestStringSize) {
		return ErrorHandler::EventActionRequestTooLarge;
	}
	const Message ParsedRequest = MessageParser::parseNested(request, requestSize);
	if (ParsedRequest.packetType != Message::TC) {
		return ErrorHandler::InvalidEventActionRequest;
	}
	if (ParsedRequest.applicationId != ApplicationId) {
		return ErrorHandler::EventActionRequestForOtherApplicationProcess;
	}
	return etl::nullopt;
}

void EventActionService::deleteEventActionDefinitions(Message& message) {
	if (!message.assertTC(ServiceType, MessageType::DeleteEventAction)) {
		return;
	}
	NumberOfEventActionDefinitions numberOfEventActionDefinitions = message.read<NumberOfEventActionDefinitions>();
	while (numberOfEventActionDefinitions-- != 0) {
		ApplicationProcessId applicationID = message.read<ApplicationProcessId>();
		EventDefinitionId eventDefinitionID = message.read<EventDefinitionId>();
		bool actionDefinitionExists = false; // NOLINT(misc-const-correctness)


		auto it = std::find_if(eventActionDefinitionMap.begin(), eventActionDefinitionMap.end(), [&](const auto& element) {
			if (element.first == eventDefinitionID) {
				actionDefinitionExists = true;
				if (element.second.applicationID != applicationID) {
					ErrorHandler::reportError(message, ErrorHandler::EventActionUnknownEventActionDefinitionError);
				} else if (element.second.enabled) {
					ErrorHandler::reportError(message, ErrorHandler::EventActionDeleteEnabledDefinitionError);
				} else {
					eventActionDefinitionMap.erase(eventActionDefinitionMap.find(eventDefinitionID));
				}
				return true;
			}
			return false;
		});
		if (not actionDefinitionExists) {
			ErrorHandler::reportError(message, ErrorHandler::EventActionUnknownEventActionDefinitionError);
		}
	}
}

void EventActionService::deleteAllEventActionDefinitions(const Message& message) {
	if (!message.assertTC(ServiceType, MessageType::DeleteAllEventAction)) {
		return;
	}
	setEventActionFunctionStatus(false);
	eventActionDefinitionMap.clear();
}

void EventActionService::enableEventActionDefinitions(Message& message) {
	if (!message.assertTC(ServiceType, MessageType::EnableEventAction)) {
		return;
	}
	NumberOfEventActionDefinitions numberOfEventActionDefinitions = message.read<NumberOfEventActionDefinitions>();
	if (numberOfEventActionDefinitions != 0U) {
		while (numberOfEventActionDefinitions-- != 0) {
			ApplicationProcessId applicationID = message.read<ApplicationProcessId>();
			EventDefinitionId eventDefinitionID = message.read<EventDefinitionId>();
			bool actionDefinitionExists = false; // NOLINT(misc-const-correctness)

			auto it = std::find_if(eventActionDefinitionMap.begin(), eventActionDefinitionMap.end(), [&](auto& element) {
				if (element.first == eventDefinitionID) {
					actionDefinitionExists = true;
					if (element.second.applicationID != applicationID) {
						ErrorHandler::reportError(message, ErrorHandler::EventActionUnknownEventActionDefinitionError);
					} else {
						element.second.enabled = true;
					}
					return true;
				}
				return false;
			});
			if (not actionDefinitionExists) {
				ErrorHandler::reportError(message, ErrorHandler::EventActionUnknownEventActionDefinitionError);
			}
		}
	} else {
		for (auto& element: eventActionDefinitionMap) {
			element.second.enabled = true;
		}
	}
}

void EventActionService::disableEventActionDefinitions(Message& message) {
	if (!message.assertTC(ServiceType, MessageType::DisableEventAction)) {
		return;
	}
	NumberOfEventActionDefinitions numberOfEventActionDefinitions = message.read<NumberOfEventActionDefinitions>();
	if (numberOfEventActionDefinitions != 0U) {
		while (numberOfEventActionDefinitions-- != 0) {
			ApplicationProcessId applicationID = message.read<ApplicationProcessId>();
			EventDefinitionId eventDefinitionID = message.read<EventDefinitionId>();
			bool actionDefinitionExists = false; // NOLINT(misc-const-correctness)

			auto it = std::find_if(eventActionDefinitionMap.begin(), eventActionDefinitionMap.end(), [&](auto& element) {
				if (element.first == eventDefinitionID) {
					actionDefinitionExists = true;
					if (element.second.applicationID != applicationID) {
						ErrorHandler::reportError(message, ErrorHandler::EventActionUnknownEventActionDefinitionError);
					} else {
						element.second.enabled = false;
					}
					return true;
				}
				return false;
			});
			if (not actionDefinitionExists) {
				ErrorHandler::reportError(message, ErrorHandler::EventActionUnknownEventActionDefinitionError);
			}
		}
	} else {
		for (auto& element: eventActionDefinitionMap) {
			element.second.enabled = false;
		}
	}
}

void EventActionService::requestEventActionDefinitionStatus(const Message& message) {
	if (!message.assertTC(ServiceType, MessageType::ReportStatusOfEachEventAction)) {
		return;
	}
	eventActionStatusReport();
}

void EventActionService::eventActionStatusReport() {
	Message report = createTM(EventActionStatusReport);
	const uint16_t count = eventActionDefinitionMap.size(); // NOLINT(cppcoreguidelines-init-variables)
	report.appendUint16(count);
	for (const auto& element: eventActionDefinitionMap) {
		report.append<ApplicationProcessId>(element.second.applicationID);
		report.append<EventDefinitionId>(element.second.eventDefinitionID);
		report.appendBoolean(element.second.enabled);
	}
	handleMessage(report);
}

void EventActionService::enableEventActionFunction(const Message& message) {
	if (!message.assertTC(ServiceType, MessageType::EnableEventActionFunction)) {
		return;
	}
	setEventActionFunctionStatus(true);
}

void EventActionService::disableEventActionFunction(const Message& message) {
	if (!message.assertTC(ServiceType, MessageType::DisableEventActionFunction)) {
		return;
	}
	setEventActionFunctionStatus(false);
}

void EventActionService::executeAction(EventDefinitionId eventDefinitionID) { // NOLINT (readability-make-member-function-const)
	if (eventActionFunctionStatus) {
		const auto definition = eventActionDefinitionMap.find(eventDefinitionID);
		if (definition != eventActionDefinitionMap.end() && definition->second.enabled) {
			const String<ECSSTCRequestStringSize>& request = definition->second.request;
			Message message = MessageParser::parse(reinterpret_cast<const uint8_t*>(request.data()), request.size());
			MessageParser::execute(message);
		}
	}
}

void EventActionService::execute(Message& message) {
	switch (message.messageType) {
		case AddEventAction:
			addEventActionDefinitions(message);
			break;
		case DeleteEventAction:
			deleteEventActionDefinitions(message);
			break;
		case DeleteAllEventAction:
			deleteAllEventActionDefinitions(message);
			break;
		case EnableEventAction:
			enableEventActionDefinitions(message);
			break;
		case DisableEventAction:
			disableEventActionDefinitions(message);
			break;
		case ReportStatusOfEachEventAction:
			requestEventActionDefinitionStatus(message);
			break;
		case EnableEventActionFunction:
			enableEventActionFunction(message);
			break;
		case DisableEventActionFunction:
			disableEventActionFunction(message);
			break;
		default:
			ErrorHandler::reportInternalError(ErrorHandler::OtherMessageType);
	}
}

#endif
