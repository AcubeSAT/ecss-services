#include "ECSS_Configuration.hpp"
#ifdef SERVICE_EVENTACTION

#include "Message.hpp"
#include "MessageParser.hpp"
#include "Services/EventActionService.hpp"

EventActionService::EventActionDefinition::EventActionDefinition(ApplicationProcessId applicationID, EventDefinitionId eventDefinitionID, const etl::span<const uint8_t>& request)
    : applicationID(applicationID), eventDefinitionID(eventDefinitionID), request(request.data(), request.size()) {}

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
		const etl::span<const uint8_t> Request(RequestData, MessageParser::readPacketSize(etl::span<const uint8_t>(RequestData, CCSDSPrimaryHeaderSize)));
		message.skipBytes(Request.size());

		const auto existingDefinition = eventActionDefinitionMap.find(eventDefinitionID);
		if ((existingDefinition != eventActionDefinitionMap.end()) && existingDefinition->second.enabled) {
			ErrorHandler::reportError(message, ErrorHandler::EventActionEnabledError);
			continue;
		}
		if (const auto RequestError = findRequestError(Request)) {
			ErrorHandler::reportError(message, *RequestError);
			continue;
		}
		if (existingDefinition != eventActionDefinitionMap.end()) {
			existingDefinition->second.applicationID = applicationID;
			existingDefinition->second.request.assign(Request.begin(), Request.end());
		} else if (eventActionDefinitionMap.full()) {
			ErrorHandler::reportError(message, ErrorHandler::EventActionDefinitionsMapIsFull);
		} else {
			eventActionDefinitionMap.insert({eventDefinitionID, EventActionDefinition(applicationID, eventDefinitionID, Request)});
		}
	}
}

bool EventActionService::canReadInstructions(const Message& message, uint32_t numberOfInstructions) {
	uint32_t instructionPosition = message.readPosition;
	for (uint32_t instruction = 0; instruction < numberOfInstructions; instruction++) {
		const uint32_t RequestPosition = instructionPosition + sizeof(ApplicationProcessId) + sizeof(EventDefinitionId);
		if ((RequestPosition + CCSDSPrimaryHeaderSize) > message.dataSize) {
			return false;
		}
		instructionPosition = RequestPosition + MessageParser::readPacketSize(etl::span<const uint8_t>(message.data.data() + RequestPosition, CCSDSPrimaryHeaderSize));
	}
	return instructionPosition <= message.dataSize;
}

etl::optional<ErrorHandler::ExecutionStartErrorType> EventActionService::findRequestError(const etl::span<const uint8_t>& request) {
	if (request.size() > ECSSTCRequestStringSize) {
		return ErrorHandler::EventActionRequestTooLarge;
	}
	const Message ParsedRequest = MessageParser::parseNested(request);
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
			const auto& request = definition->second.request;
			Message message = MessageParser::parse(etl::span<const uint8_t>(reinterpret_cast<const uint8_t*>(request.data()), request.size()));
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
