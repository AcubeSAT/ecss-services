#include <Message.hpp>
#include <ServicePool.hpp>
#include <Services/EventActionService.hpp>
#include <catch2/catch_all.hpp>
#include <etl/String.hpp>
#include <limits>
#include <optional>
#include "ServiceTests.hpp"

EventActionService& eventActionService = Services.eventAction;

static constexpr ApplicationProcessId EventApplicationID = 0;
static constexpr uint8_t SingleDefinition = 1;
static constexpr uint64_t SingleError = 1;
static constexpr ApplicationProcessId OtherApplicationId = ApplicationId + 1;

/**
 * Appends a TC[19,1] instruction, with the bytes of @p request as its request.
 */
static void appendEventAction(Message& addDefinitions, ApplicationProcessId applicationID, EventDefinitionId eventDefinitionID, const etl::istring& request) {
	addDefinitions.append<ApplicationProcessId>(applicationID);
	addDefinitions.append<EventDefinitionId>(eventDefinitionID);
	addDefinitions.appendString(request);
}

/**
 * Appends a TC[19,1] instruction, with @p action as its request.
 */
static void appendEventAction(Message& addDefinitions, ApplicationProcessId applicationID, EventDefinitionId eventDefinitionID, const Message& action) {
	appendEventAction(addDefinitions, applicationID, eventDefinitionID, MessageParser::compose(action));
}

static void addEventAction(EventDefinitionId eventDefinitionID, const Message& action) {
	Message addDefinition(EventActionService::ServiceType, EventActionService::MessageType::AddEventAction, Message::TC, ApplicationId);
	addDefinition.appendUint8(SingleDefinition);
	appendEventAction(addDefinition, EventApplicationID, eventDefinitionID, action);
	MessageParser::execute(addDefinition);
}

/**
 * Initializes 9 Event Action Definitions with eventDefinitionIDs = {0, 4, 2, 12, 1, 5, 8, 23, 3}
 */
void initializeEventActionDefinitions() {
	Message addDefinitions(EventActionService::ServiceType, EventActionService::MessageType::AddEventAction, Message::TC, 0);
	constexpr uint8_t DefinitionCount = 9;
	ApplicationProcessId applicationIDs[DefinitionCount] = {1, 0, 1, 0, 0, 2, 0, 1, 0};
	EventDefinitionId eventDefinitionIDs[DefinitionCount] = {0, 4, 2, 12, 1, 5, 8, 23, 3};
	const Message Action(TestService::ServiceType, TestService::MessageType::AreYouAliveTest, Message::TC, ApplicationId);
	addDefinitions.appendUint8(DefinitionCount);
	for (auto i = 0; i < DefinitionCount; i++) {
		appendEventAction(addDefinitions, applicationIDs[i], eventDefinitionIDs[i], Action);
	}
	MessageParser::execute(addDefinitions);

	REQUIRE(eventActionService.eventActionDefinitionMap.size() == DefinitionCount);
	for (auto i = 0; i < DefinitionCount; i++) {
		REQUIRE(eventActionService.eventActionDefinitionMap.contains(eventDefinitionIDs[i]));
	}
}

static void enableEventAction(EventDefinitionId eventDefinitionID) {
	Message enableDefinition(EventActionService::ServiceType, EventActionService::MessageType::EnableEventAction, Message::TC, 0);
	enableDefinition.appendUint8(SingleDefinition);
	enableDefinition.append<ApplicationProcessId>(EventApplicationID);
	enableDefinition.append<EventDefinitionId>(eventDefinitionID);
	MessageParser::execute(enableDefinition);
}

TEST_CASE("Add event-action definitions TC[19,1]", "[service][st19]") {
	SECTION("Add an event-action definition to check if the values are inserted correctly") {
		constexpr EventDefinitionId DefinitionID = 2;
		const Message Action(TestService::ServiceType, TestService::MessageType::AreYouAliveTest, Message::TC, ApplicationId);
		addEventAction(DefinitionID, Action);

		auto element = eventActionService.eventActionDefinitionMap.find(DefinitionID);
		REQUIRE(element != eventActionService.eventActionDefinitionMap.end());
		CHECK(element->second.applicationID == EventApplicationID);
		CHECK(element->second.eventDefinitionID == DefinitionID);
		CHECK(!element->second.enabled);
		CHECK(element->second.request == MessageParser::compose(Action));
	}

	SECTION("Adding multiple event-action definitions for different events") {
		Message addDefinitions(EventActionService::ServiceType, EventActionService::MessageType::AddEventAction, Message::TC, 0);
		constexpr uint8_t DefinitionCount = 3;
		ApplicationProcessId applicationIDs[DefinitionCount] = {0, 1, 2};
		EventDefinitionId eventDefinitionIDs[DefinitionCount] = {3, 5, 4};
		const Message Actions[DefinitionCount] = {Message(TestService::ServiceType, TestService::MessageType::AreYouAliveTest, Message::TC, ApplicationId),
		                                          Message(TestService::ServiceType, TestService::MessageType::OnBoardConnectionTest, Message::TC, ApplicationId),
		                                          Message(EventActionService::ServiceType, EventActionService::MessageType::DeleteAllEventAction, Message::TC, ApplicationId)};
		addDefinitions.appendUint8(DefinitionCount);
		for (auto i = 0; i < DefinitionCount; i++) {
			appendEventAction(addDefinitions, applicationIDs[i], eventDefinitionIDs[i], Actions[i]);
		}
		MessageParser::execute(addDefinitions);

		for (auto i = 0; i < DefinitionCount; i++) {
			auto element = eventActionService.eventActionDefinitionMap.find(eventDefinitionIDs[i]);
			REQUIRE(element != eventActionService.eventActionDefinitionMap.end());
			CHECK(element->second.applicationID == applicationIDs[i]);
			CHECK(element->second.eventDefinitionID == eventDefinitionIDs[i]);
			CHECK(element->second.request == MessageParser::compose(Actions[i]));
			CHECK(!element->second.enabled);
		}

		eventActionService.eventActionDefinitionMap.clear();
		ServiceTests::reset();
	}

	SECTION("Add an event definition ID that already exists") {
		constexpr EventDefinitionId DefinitionID = 3;
		constexpr ApplicationProcessId FirstApplicationID = 1;
		constexpr ApplicationProcessId SecondApplicationID = 6;
		constexpr ApplicationProcessId ReplacingApplicationID = 3;
		constexpr uint8_t DefinitionCount = 2;
		const Message Action(TestService::ServiceType, TestService::MessageType::AreYouAliveTest, Message::TC, ApplicationId);
		const Message ReplacingAction(TestService::ServiceType, TestService::MessageType::OnBoardConnectionTest, Message::TC, ApplicationId);
		Message addDefinitions(EventActionService::ServiceType, EventActionService::MessageType::AddEventAction, Message::TC, 0);
		addDefinitions.appendUint8(DefinitionCount);
		appendEventAction(addDefinitions, FirstApplicationID, DefinitionID, Action);
		appendEventAction(addDefinitions, SecondApplicationID, DefinitionID, Action);
		MessageParser::execute(addDefinitions);
		REQUIRE(eventActionService.eventActionDefinitionMap.count(DefinitionID) == SingleDefinition);
		CHECK(eventActionService.eventActionDefinitionMap.find(DefinitionID)->second.applicationID == SecondApplicationID);

		Message replaceDefinition(EventActionService::ServiceType, EventActionService::MessageType::AddEventAction, Message::TC, ApplicationId);
		replaceDefinition.appendUint8(SingleDefinition);
		appendEventAction(replaceDefinition, ReplacingApplicationID, DefinitionID, ReplacingAction);
		MessageParser::execute(replaceDefinition);

		auto element = eventActionService.eventActionDefinitionMap.find(DefinitionID);
		REQUIRE(element != eventActionService.eventActionDefinitionMap.end());
		CHECK(element->second.applicationID == ReplacingApplicationID);
		CHECK(element->second.request == MessageParser::compose(ReplacingAction));


		eventActionService.eventActionDefinitionMap.clear();
		ServiceTests::reset();
	}

	SECTION("Add an event action definition that is already enabled") {
		const EventDefinitionId enabledEventDefinitionID = 3;
		const EventDefinitionId newEventDefinitionID = 4;
		const ApplicationProcessId rejectedApplicationID = 5;
		const ApplicationProcessId newApplicationID = 1;
		constexpr uint8_t DefinitionCount = 2;
		const Message Action(TestService::ServiceType, TestService::MessageType::AreYouAliveTest, Message::TC, ApplicationId);
		addEventAction(enabledEventDefinitionID, Action);
		enableEventAction(enabledEventDefinitionID);

		const Message OtherAction(TestService::ServiceType, TestService::MessageType::OnBoardConnectionTest, Message::TC, ApplicationId);
		Message addDefinitions(EventActionService::ServiceType, EventActionService::MessageType::AddEventAction, Message::TC, 0);
		addDefinitions.appendUint8(DefinitionCount);
		appendEventAction(addDefinitions, rejectedApplicationID, enabledEventDefinitionID, OtherAction);
		appendEventAction(addDefinitions, newApplicationID, newEventDefinitionID, OtherAction);
		MessageParser::execute(addDefinitions);

		CHECK(ServiceTests::thrownError(ErrorHandler::EventActionEnabledError));
		CHECK(ServiceTests::countErrors() == SingleError);
		CHECK(eventActionService.eventActionDefinitionMap.size() == DefinitionCount);
		REQUIRE(eventActionService.eventActionDefinitionMap.count(newEventDefinitionID) == SingleDefinition);
		CHECK(eventActionService.eventActionDefinitionMap.find(newEventDefinitionID)->second.applicationID == newApplicationID);
		CHECK(eventActionService.eventActionDefinitionMap.find(newEventDefinitionID)->second.request == MessageParser::compose(OtherAction));

		ServiceTests::reset();
	}

	SECTION("Add an event action definition that is already enabled with a request for another application process") {
		constexpr EventDefinitionId EnabledEventDefinitionID = 3;
		const Message Action(TestService::ServiceType, TestService::MessageType::AreYouAliveTest, Message::TC, ApplicationId);
		const Message OtherApplicationAction(TestService::ServiceType, TestService::MessageType::AreYouAliveTest, Message::TC, OtherApplicationId);
		addEventAction(EnabledEventDefinitionID, Action);
		enableEventAction(EnabledEventDefinitionID);
		addEventAction(EnabledEventDefinitionID, OtherApplicationAction);

		CHECK(ServiceTests::countErrors() == SingleError);
		CHECK(ServiceTests::thrownError(ErrorHandler::EventActionEnabledError));
		REQUIRE(eventActionService.eventActionDefinitionMap.count(EnabledEventDefinitionID) == SingleDefinition);
		CHECK(eventActionService.eventActionDefinitionMap.find(EnabledEventDefinitionID)->second.request == MessageParser::compose(Action));

		ServiceTests::reset();
	}

	SECTION("Add an event-action definition when the eventActionDefinitionMap is full") {
		const Message Action(TestService::ServiceType, TestService::MessageType::AreYouAliveTest, Message::TC, ApplicationId);
		for (EventDefinitionId eventDefinitionID = 0; eventDefinitionID < ECSSEventActionStructMapSize; ++eventDefinitionID) {
			addEventAction(eventDefinitionID, Action);
		}
		REQUIRE(eventActionService.eventActionDefinitionMap.full());

		const EventDefinitionId newEventDefinitionID = ECSSEventActionStructMapSize;
		const EventDefinitionId otherNewEventDefinitionID = ECSSEventActionStructMapSize + 1;
		constexpr uint8_t NewDefinitionCount = 2;
		constexpr EventDefinitionId ReplacedEventDefinitionID = 0;
		const Message ReplacingAction(TestService::ServiceType, TestService::MessageType::OnBoardConnectionTest, Message::TC, ApplicationId);
		Message addDefinitions(EventActionService::ServiceType, EventActionService::MessageType::AddEventAction, Message::TC, 0);
		addDefinitions.appendUint8(NewDefinitionCount + SingleDefinition);
		appendEventAction(addDefinitions, EventApplicationID, newEventDefinitionID, Action);
		appendEventAction(addDefinitions, EventApplicationID, otherNewEventDefinitionID, Action);
		appendEventAction(addDefinitions, EventApplicationID, ReplacedEventDefinitionID, ReplacingAction);
		MessageParser::execute(addDefinitions);

		CHECK(ServiceTests::countThrownErrors(ErrorHandler::EventActionDefinitionsMapIsFull) == NewDefinitionCount);
		CHECK(ServiceTests::countErrors() == NewDefinitionCount);
		CHECK(eventActionService.eventActionDefinitionMap.full());
		REQUIRE(eventActionService.eventActionDefinitionMap.count(ReplacedEventDefinitionID) == SingleDefinition);
		CHECK(eventActionService.eventActionDefinitionMap.find(ReplacedEventDefinitionID)->second.request == MessageParser::compose(ReplacingAction));
		eventActionService.eventActionDefinitionMap.clear();
	}

}

TEST_CASE("Add event-action definitions with more instructions than their data holds TC[19,1]", "[service][st19]") {
	Services.reset();
	constexpr EventDefinitionId DefinitionID = 1;
	constexpr EventDefinitionId TruncatedEventDefinitionID = 2;
	constexpr uint8_t DefinitionCount = 2;
	const Message Action(TestService::ServiceType, TestService::MessageType::AreYouAliveTest, Message::TC, ApplicationId);
	String<CCSDSMaxMessageSize> truncatedRequest = MessageParser::compose(Action);
	Message addDefinitions(EventActionService::ServiceType, EventActionService::MessageType::AddEventAction, Message::TC, ApplicationId);

	SECTION("The count of instructions is missing") {
		MessageParser::execute(addDefinitions);

		CHECK(ServiceTests::countErrors() == SingleError);
		CHECK(ServiceTests::thrownError(ErrorHandler::MessageTooShort));
		CHECK(eventActionService.eventActionDefinitionMap.empty());
	}

	SECTION("The count is larger than the number of instructions") {
		constexpr uint8_t LargestDefinitionCount = std::numeric_limits<uint8_t>::max();
		addDefinitions.appendUint8(LargestDefinitionCount);
		appendEventAction(addDefinitions, EventApplicationID, DefinitionID, Action);
		MessageParser::execute(addDefinitions);

		CHECK(ServiceTests::countErrors() == SingleError);
		CHECK(ServiceTests::thrownError(ErrorHandler::MessageTooShort));
		CHECK(eventActionService.eventActionDefinitionMap.empty());
	}

	SECTION("The request of the last instruction runs past the end of the data") {
		truncatedRequest.pop_back();
		addDefinitions.appendUint8(DefinitionCount);
		appendEventAction(addDefinitions, EventApplicationID, DefinitionID, Action);
		appendEventAction(addDefinitions, EventApplicationID, TruncatedEventDefinitionID, truncatedRequest);
		MessageParser::execute(addDefinitions);

		CHECK(ServiceTests::countErrors() == SingleError);
		CHECK(ServiceTests::thrownError(ErrorHandler::MessageTooShort));
		CHECK(eventActionService.eventActionDefinitionMap.empty());
	}

	SECTION("The last instruction ends inside the primary header of its request") {
		truncatedRequest.resize(CCSDSPrimaryHeaderSize - 1);
		addDefinitions.appendUint8(DefinitionCount);
		appendEventAction(addDefinitions, EventApplicationID, DefinitionID, Action);
		appendEventAction(addDefinitions, EventApplicationID, TruncatedEventDefinitionID, truncatedRequest);
		MessageParser::execute(addDefinitions);

		CHECK(ServiceTests::countErrors() == SingleError);
		CHECK(ServiceTests::thrownError(ErrorHandler::MessageTooShort));
		CHECK(eventActionService.eventActionDefinitionMap.empty());
	}
}

TEST_CASE("Add event-action definitions with a request for another application process TC[19,1]", "[service][st19]") {
	Services.reset();
	constexpr EventDefinitionId RejectedEventDefinitionID = 1;
	constexpr EventDefinitionId DefinitionID = 2;
	constexpr uint8_t DefinitionCount = 2;
	const Message Action(TestService::ServiceType, TestService::MessageType::AreYouAliveTest, Message::TC, ApplicationId);
	const Message ExistingAction(TestService::ServiceType, TestService::MessageType::OnBoardConnectionTest, Message::TC, ApplicationId);
	const Message OtherApplicationAction(TestService::ServiceType, TestService::MessageType::AreYouAliveTest, Message::TC, OtherApplicationId);
	addEventAction(RejectedEventDefinitionID, ExistingAction);

	Message addDefinitions(EventActionService::ServiceType, EventActionService::MessageType::AddEventAction, Message::TC, ApplicationId);
	addDefinitions.appendUint8(DefinitionCount);
	appendEventAction(addDefinitions, EventApplicationID, RejectedEventDefinitionID, OtherApplicationAction);
	appendEventAction(addDefinitions, EventApplicationID, DefinitionID, Action);
	MessageParser::execute(addDefinitions);

	CHECK(ServiceTests::countErrors() == SingleError);
	CHECK(ServiceTests::thrownError(ErrorHandler::EventActionRequestForOtherApplicationProcess));
	CHECK(eventActionService.eventActionDefinitionMap.size() == DefinitionCount);
	REQUIRE(eventActionService.eventActionDefinitionMap.count(RejectedEventDefinitionID) == SingleDefinition);
	CHECK(eventActionService.eventActionDefinitionMap.find(RejectedEventDefinitionID)->second.request == MessageParser::compose(ExistingAction));
	REQUIRE(eventActionService.eventActionDefinitionMap.count(DefinitionID) == SingleDefinition);
	CHECK(eventActionService.eventActionDefinitionMap.find(DefinitionID)->second.request == MessageParser::compose(Action));
}

TEST_CASE("Add event-action definitions with a request that cannot be parsed as a TC packet TC[19,1]", "[service][st19]") {
	Services.reset();
	constexpr EventDefinitionId RejectedEventDefinitionID = 1;
	constexpr EventDefinitionId DefinitionID = 2;
	constexpr uint8_t DefinitionCount = 2;
	constexpr char UnsupportedPUSVersion = 0;
	const Message Action(TestService::ServiceType, TestService::MessageType::AreYouAliveTest, Message::TC, ApplicationId);
	const Message Telemetry(TestService::ServiceType, TestService::MessageType::AreYouAliveTest, Message::TM, ApplicationId);
	Message addDefinitions(EventActionService::ServiceType, EventActionService::MessageType::AddEventAction, Message::TC, ApplicationId);
	addDefinitions.appendUint8(DefinitionCount);

	SECTION("The PUS version of the request is not 2") {
		String<CCSDSMaxMessageSize> unparsableRequest = MessageParser::compose(Action);
		unparsableRequest[CCSDSPrimaryHeaderSize] = UnsupportedPUSVersion;
		ServiceTests::updateCRC(unparsableRequest);
		appendEventAction(addDefinitions, EventApplicationID, RejectedEventDefinitionID, unparsableRequest);
		appendEventAction(addDefinitions, EventApplicationID, DefinitionID, Action);
		MessageParser::execute(addDefinitions);

		CHECK(ServiceTests::countErrors() == SingleError);
		CHECK(ServiceTests::thrownError(ErrorHandler::InvalidEventActionRequest));
		CHECK(eventActionService.eventActionDefinitionMap.size() == SingleDefinition);
		CHECK(eventActionService.eventActionDefinitionMap.count(DefinitionID) == SingleDefinition);
	}

	SECTION("The request is a telemetry packet") {
		appendEventAction(addDefinitions, EventApplicationID, RejectedEventDefinitionID, Telemetry);
		appendEventAction(addDefinitions, EventApplicationID, DefinitionID, Action);
		MessageParser::execute(addDefinitions);

		CHECK(ServiceTests::countErrors() == SingleError);
		CHECK(ServiceTests::thrownError(ErrorHandler::InvalidEventActionRequest));
		CHECK(eventActionService.eventActionDefinitionMap.size() == SingleDefinition);
		CHECK(eventActionService.eventActionDefinitionMap.count(DefinitionID) == SingleDefinition);
	}

	SECTION("The request is a telemetry packet whose PUS version is not 2") {
		String<CCSDSMaxMessageSize> unparsableRequest = MessageParser::compose(Telemetry);
		unparsableRequest[CCSDSPrimaryHeaderSize] = UnsupportedPUSVersion;
		ServiceTests::updateCRC(unparsableRequest);
		appendEventAction(addDefinitions, EventApplicationID, RejectedEventDefinitionID, unparsableRequest);
		appendEventAction(addDefinitions, EventApplicationID, DefinitionID, Action);
		MessageParser::execute(addDefinitions);

		CHECK(ServiceTests::countErrors() == SingleError);
		CHECK(ServiceTests::thrownError(ErrorHandler::InvalidEventActionRequest));
		CHECK(eventActionService.eventActionDefinitionMap.size() == SingleDefinition);
		CHECK(eventActionService.eventActionDefinitionMap.count(DefinitionID) == SingleDefinition);
	}

	if constexpr (ECSSCRCIncluded) {
		SECTION("The CRC of the request is wrong") {
			constexpr char FlippedBit = 1;
			constexpr uint64_t ErrorCount = 2;
			String<CCSDSMaxMessageSize> unparsableRequest = MessageParser::compose(Action);
			unparsableRequest.back() ^= FlippedBit;
			appendEventAction(addDefinitions, EventApplicationID, RejectedEventDefinitionID, unparsableRequest);
			appendEventAction(addDefinitions, EventApplicationID, DefinitionID, Action);
			MessageParser::execute(addDefinitions);

			CHECK(ServiceTests::countErrors() == ErrorCount);
			CHECK(ServiceTests::thrownError(ErrorHandler::InvalidCRC));
			CHECK(ServiceTests::thrownError(ErrorHandler::InvalidEventActionRequest));
			CHECK(eventActionService.eventActionDefinitionMap.size() == SingleDefinition);
			CHECK(eventActionService.eventActionDefinitionMap.count(DefinitionID) == SingleDefinition);
		}
	}
}

TEST_CASE("Add an event-action definition whose request is of a type this build doesn't execute TC[19,1]", "[service][st19]") {
	Services.reset();
	constexpr EventDefinitionId DefinitionID = 1;
	const Message ReportTypeAction(TestService::ServiceType, TestService::MessageType::AreYouAliveTestReport, Message::TC, ApplicationId);
	addEventAction(DefinitionID, ReportTypeAction);

	CHECK(ServiceTests::hasNoErrors());
	REQUIRE(eventActionService.eventActionDefinitionMap.count(DefinitionID) == SingleDefinition);

	enableEventAction(DefinitionID);
	eventActionService.executeAction(DefinitionID);
	CHECK(ServiceTests::thrownError(ErrorHandler::OtherMessageType));
}

TEST_CASE("Add event-action definitions with a request larger than a definition can hold TC[19,1]", "[service][st19]") {
	Services.reset();
	constexpr EventDefinitionId DefinitionID = 1;
	constexpr uint8_t RequestByte = 0xAB;
	Message action(TestService::ServiceType, TestService::MessageType::AreYouAliveTest, Message::TC, ApplicationId);
	const uint16_t LargestDataSize = ECSSTCRequestStringSize - MessageParser::compose(action).size();
	while (action.dataSize < LargestDataSize) {
		action.appendUint8(RequestByte);
	}

	SECTION("The largest request") {
		addEventAction(DefinitionID, action);

		CHECK(ServiceTests::hasNoErrors());
		REQUIRE(eventActionService.eventActionDefinitionMap.count(DefinitionID) == SingleDefinition);
		CHECK(eventActionService.eventActionDefinitionMap.find(DefinitionID)->second.request == MessageParser::compose(action));
	}

	SECTION("One byte larger than the largest request") {
		action.appendUint8(RequestByte);
		addEventAction(DefinitionID, action);

		CHECK(ServiceTests::countErrors() == SingleError);
		CHECK(ServiceTests::thrownError(ErrorHandler::EventActionRequestTooLarge));
		CHECK(eventActionService.eventActionDefinitionMap.empty());
	}
}

TEST_CASE("Enable event-action definitions TC[19,4]", "[service][st19]") {
	SECTION("Simple enable some event-action definitions") {
		initializeEventActionDefinitions();

		auto element = eventActionService.eventActionDefinitionMap.find(4);
		REQUIRE(!element->second.enabled);
		REQUIRE(!eventActionService.eventActionDefinitionMap.find(1)->second.enabled);

		Message enableDefinitions(EventActionService::ServiceType, EventActionService::MessageType::EnableEventAction, Message::TC, 0);
		enableDefinitions.appendUint8(3);
		enableDefinitions.append<ApplicationProcessId>(0);
		enableDefinitions.append<EventDefinitionId>(4);
		enableDefinitions.append<ApplicationProcessId>(1);
		enableDefinitions.append<EventDefinitionId>(2);
		enableDefinitions.append<ApplicationProcessId>(0);
		enableDefinitions.append<EventDefinitionId>(1);
		MessageParser::execute(enableDefinitions);

		CHECK(element->second.enabled);
		CHECK(eventActionService.eventActionDefinitionMap.find(1)->second.enabled);
	}

	SECTION("Trying to enable an unknown definition") {
		Message enableDefinition(EventActionService::ServiceType, EventActionService::MessageType::EnableEventAction, Message::TC, 0);
		enableDefinition.appendUint8(1);
		enableDefinition.append<ApplicationProcessId>(1);
		enableDefinition.append<EventDefinitionId>(7);
		MessageParser::execute(enableDefinition);

		CHECK(ServiceTests::thrownError(ErrorHandler::EventActionUnknownEventActionDefinitionError));
		CHECK(ServiceTests::countErrors() == 1);
	}

	SECTION("Trying to enable an existing event-action definition with the wrong event definition ID") {
		Message enableDefinitions(EventActionService::ServiceType, EventActionService::MessageType::EnableEventAction, Message::TC, 0);
		enableDefinitions.appendUint8(2);
		enableDefinitions.append<ApplicationProcessId>(1);
		enableDefinitions.append<EventDefinitionId>(4);
		enableDefinitions.append<ApplicationProcessId>(1);
		enableDefinitions.append<EventDefinitionId>(3);
		MessageParser::execute(enableDefinitions);

		CHECK(ServiceTests::thrownError(ErrorHandler::EventActionUnknownEventActionDefinitionError));
		CHECK(ServiceTests::countErrors() == 2);

		eventActionService.eventActionDefinitionMap.clear();
	}

	SECTION("Enable all event action definitions") {
		initializeEventActionDefinitions();

		Message enableAllDefinitions(EventActionService::ServiceType, EventActionService::MessageType::EnableEventAction, Message::TC, 0);
		enableAllDefinitions.appendUint8(0);
		MessageParser::execute(enableAllDefinitions);

		for (const auto& iterator: eventActionService.eventActionDefinitionMap) {
			CHECK(iterator.second.enabled);
		}

		eventActionService.eventActionDefinitionMap.clear();
	}
}

TEST_CASE("Delete event-action definitions TC[19,2]", "[service][st19]") {
	SECTION("Delete an event-action definition") {
		initializeEventActionDefinitions();

		Message deleteDefinition(EventActionService::ServiceType, EventActionService::MessageType::DeleteEventAction, Message::TC, 0);
		deleteDefinition.appendUint8(2);
		deleteDefinition.append<ApplicationProcessId>(1);
		deleteDefinition.append<EventDefinitionId>(2);
		deleteDefinition.append<ApplicationProcessId>(2);
		deleteDefinition.append<EventDefinitionId>(5);
		MessageParser::execute(deleteDefinition);

		REQUIRE(eventActionService.eventActionDefinitionMap.count(0) == 1);
		REQUIRE(eventActionService.eventActionDefinitionMap.count(2) == 0);
		REQUIRE(eventActionService.eventActionDefinitionMap.count(1) == 1);
		REQUIRE(eventActionService.eventActionDefinitionMap.count(5) == 0);
	}

	SECTION("Trying to delete an enabled event-action definition") {
		Message enableDefinition(EventActionService::ServiceType, EventActionService::MessageType::EnableEventAction, Message::TC, 0);
		enableDefinition.appendUint8(1);
		enableDefinition.append<ApplicationProcessId>(0);
		enableDefinition.append<EventDefinitionId>(1);
		MessageParser::execute(enableDefinition);

		Message deleteDefinition(EventActionService::ServiceType, EventActionService::MessageType::DeleteEventAction, Message::TC, 0);
		deleteDefinition.appendUint8(1);
		deleteDefinition.append<ApplicationProcessId>(0);
		deleteDefinition.append<EventDefinitionId>(1);
		MessageParser::execute(deleteDefinition);

		CHECK(ServiceTests::thrownError(ErrorHandler::EventActionDeleteEnabledDefinitionError));
		CHECK(ServiceTests::countErrors() == 1);
	}

	SECTION("Trying to delete an unknown event-action definition") {
		Message deleteDefinition(EventActionService::ServiceType, EventActionService::MessageType::DeleteEventAction, Message::TC, 0);
		deleteDefinition.appendUint8(1);
		deleteDefinition.append<ApplicationProcessId>(1);
		deleteDefinition.append<EventDefinitionId>(8);
		MessageParser::execute(deleteDefinition);

		CHECK(ServiceTests::thrownError(ErrorHandler::EventActionUnknownEventActionDefinitionError));
		CHECK(ServiceTests::countErrors() == 1);
	}

	SECTION("Trying to delete an existing event-action definition with the wrong event definition ID") {
		Message deleteDefinition(EventActionService::ServiceType, EventActionService::MessageType::DeleteEventAction, Message::TC, 0);
		deleteDefinition.appendUint8(2);
		deleteDefinition.append<ApplicationProcessId>(0);
		deleteDefinition.append<EventDefinitionId>(0);
		deleteDefinition.append<ApplicationProcessId>(0);
		deleteDefinition.append<EventDefinitionId>(5);
		MessageParser::execute(deleteDefinition);

		CHECK(ServiceTests::thrownError(ErrorHandler::EventActionUnknownEventActionDefinitionError));
		CHECK(ServiceTests::countErrors() == 2);

		eventActionService.eventActionDefinitionMap.clear();
	}
}

TEST_CASE("Delete all event-action definitions TC[19,3]", "[service][st19]") {
	initializeEventActionDefinitions();

	REQUIRE(eventActionService.eventActionDefinitionMap.size() == 9);

	Message deleteAllDefinitions(EventActionService::ServiceType, EventActionService::MessageType::DeleteAllEventAction, Message::TC, 0);
	MessageParser::execute(deleteAllDefinitions);

	CHECK(eventActionService.eventActionDefinitionMap.empty());
}

TEST_CASE("Disable event-action definitions TC[19,5]", "[service][st19]") {
	SECTION("Simple disable some event-action definitions") {
		initializeEventActionDefinitions();

		Message enableDefinitions(EventActionService::ServiceType, EventActionService::MessageType::EnableEventAction, Message::TC, 0);
		enableDefinitions.appendUint8(4);
		enableDefinitions.append<ApplicationProcessId>(0);
		enableDefinitions.append<EventDefinitionId>(4);
		enableDefinitions.append<ApplicationProcessId>(1);
		enableDefinitions.append<EventDefinitionId>(2);
		enableDefinitions.append<ApplicationProcessId>(0);
		enableDefinitions.append<EventDefinitionId>(1);
		enableDefinitions.append<ApplicationProcessId>(1);
		enableDefinitions.append<EventDefinitionId>(23);
		MessageParser::execute(enableDefinitions);

		auto range = eventActionService.eventActionDefinitionMap.find(4);
		REQUIRE(range->second.enabled);
		REQUIRE(eventActionService.eventActionDefinitionMap.find(1)->second.enabled);

		Message disableDefinitions(EventActionService::ServiceType, EventActionService::MessageType::DisableEventAction, Message::TC, 0);
		disableDefinitions.appendUint8(4);
		disableDefinitions.append<ApplicationProcessId>(0);
		disableDefinitions.append<EventDefinitionId>(4);
		disableDefinitions.append<ApplicationProcessId>(2);
		disableDefinitions.append<EventDefinitionId>(5);
		disableDefinitions.append<ApplicationProcessId>(1);
		disableDefinitions.append<EventDefinitionId>(2);
		disableDefinitions.append<ApplicationProcessId>(0);
		disableDefinitions.append<EventDefinitionId>(1);
		MessageParser::execute(disableDefinitions);

		CHECK(!range->second.enabled);
		CHECK(!eventActionService.eventActionDefinitionMap.find(5)->second.enabled);
		CHECK(!eventActionService.eventActionDefinitionMap.find(1)->second.enabled);
	}

	SECTION("Trying to disable unknown definitions") {
		Message disableDefinitions(EventActionService::ServiceType, EventActionService::MessageType::DisableEventAction, Message::TC, 0);
		disableDefinitions.appendUint8(2);
		disableDefinitions.append<ApplicationProcessId>(1);
		disableDefinitions.append<EventDefinitionId>(6);
		disableDefinitions.append<ApplicationProcessId>(0);
		disableDefinitions.append<EventDefinitionId>(13);
		MessageParser::execute(disableDefinitions);

		CHECK(ServiceTests::thrownError(ErrorHandler::EventActionUnknownEventActionDefinitionError));
		CHECK(ServiceTests::countErrors() == 2);
	}

	SECTION("Trying to disable an existing event-action definition with the wrong event definition ID") {
		Message disableDefinitions(EventActionService::ServiceType, EventActionService::MessageType::DisableEventAction, Message::TC, 0);
		disableDefinitions.appendUint8(2);
		disableDefinitions.append<ApplicationProcessId>(1);
		disableDefinitions.append<EventDefinitionId>(5);
		disableDefinitions.append<ApplicationProcessId>(0);
		disableDefinitions.append<EventDefinitionId>(5);
		MessageParser::execute(disableDefinitions);

		CHECK(ServiceTests::thrownError(ErrorHandler::EventActionUnknownEventActionDefinitionError));
		CHECK(ServiceTests::countErrors() == 2);
	}

	SECTION("Disable all event action definitions") {
		REQUIRE(!eventActionService.eventActionDefinitionMap.empty());

		Message enableAllDefinitions(EventActionService::ServiceType, EventActionService::MessageType::EnableEventAction, Message::TC, 0);
		enableAllDefinitions.appendUint8(0);
		MessageParser::execute(enableAllDefinitions);

		Message disableAllDefinitions(EventActionService::ServiceType, EventActionService::MessageType::DisableEventAction, Message::TC, 0);
		disableAllDefinitions.appendUint8(0);
		MessageParser::execute(disableAllDefinitions);

		for (const auto& iterator: eventActionService.eventActionDefinitionMap) {
			CHECK(!iterator.second.enabled);
		}
	}
}

TEST_CASE("Request event-action definition status TC[19,6]", "[service][st19]") {
	Message statusRequest(EventActionService::ServiceType, EventActionService::MessageType::ReportStatusOfEachEventAction, Message::TC, 0);
	MessageParser::execute(statusRequest);
	REQUIRE(ServiceTests::hasOneMessage());

	Message report = ServiceTests::get(0);
	CHECK(report.messageType == 7);
}

TEST_CASE("Event-action status report TM[19,7]", "[service][st19]") {
	constexpr ApplicationProcessId DefinitionApplicationID = 1;
	constexpr EventDefinitionId EnabledEventDefinitionID = 0;
	constexpr EventDefinitionId DisabledEventDefinitionID = 2;
	constexpr uint8_t DefinitionCount = 2;
	const Message Action(TestService::ServiceType, TestService::MessageType::AreYouAliveTest, Message::TC, ApplicationId);
	Message addDefinitions(EventActionService::ServiceType, EventActionService::MessageType::AddEventAction, Message::TC, 0);
	addDefinitions.appendUint8(DefinitionCount);
	appendEventAction(addDefinitions, DefinitionApplicationID, EnabledEventDefinitionID, Action);
	appendEventAction(addDefinitions, DefinitionApplicationID, DisabledEventDefinitionID, Action);
	MessageParser::execute(addDefinitions);

	Message enableDefinition(EventActionService::ServiceType, EventActionService::MessageType::EnableEventAction, Message::TC,
	                         0);
	enableDefinition.appendUint8(SingleDefinition);
	enableDefinition.append<ApplicationProcessId>(DefinitionApplicationID);
	enableDefinition.append<EventDefinitionId>(EnabledEventDefinitionID);
	MessageParser::execute(enableDefinition);

	eventActionService.eventActionStatusReport();
	REQUIRE(ServiceTests::hasOneMessage());

	Message report = ServiceTests::get(0);
	CHECK(report.readUint16() == DefinitionCount);
	CHECK(report.read<ApplicationProcessId>() == DefinitionApplicationID);
	CHECK(report.read<EventDefinitionId>() == EnabledEventDefinitionID);
	CHECK(report.readBoolean());
	CHECK(report.read<ApplicationProcessId>() == DefinitionApplicationID);
	CHECK(report.read<EventDefinitionId>() == DisabledEventDefinitionID);
	CHECK(not report.readBoolean());
}

TEST_CASE("Enable event-action function TC[19,8]", "[service][st19]") {
	Message message(EventActionService::ServiceType, EventActionService::MessageType::EnableEventActionFunction, Message::TC, 0);
	eventActionService.enableEventActionFunction(message);
	CHECK(eventActionService.getEventActionFunctionStatus());
}

TEST_CASE("Disable event-action function TC[19,9]", "[service][st19]") {
	Message message(EventActionService::ServiceType, EventActionService::MessageType::DisableEventActionFunction, Message::TC, 0);
	eventActionService.disableEventActionFunction(message);
	CHECK(eventActionService.getEventActionFunctionStatus() == false);
}

TEST_CASE("Execute a TC request", "[service][st19]") {
	SECTION("Action: Delete the event-action definition that follows it") {
		const EventDefinitionId deletingEventDefinitionID = 20;
		const EventDefinitionId followingEventDefinitionID = 21;
		const EventDefinitionId lastEventDefinitionID = 22;
		const Message OtherAction(TestService::ServiceType, TestService::MessageType::AreYouAliveTest, Message::TC, ApplicationId);
		Message deleteDefinition(EventActionService::ServiceType, EventActionService::MessageType::DeleteEventAction, Message::TC, ApplicationId);
		deleteDefinition.appendUint8(1);
		deleteDefinition.append<ApplicationProcessId>(EventApplicationID);
		deleteDefinition.append<EventDefinitionId>(followingEventDefinitionID);

		addEventAction(deletingEventDefinitionID, deleteDefinition);
		addEventAction(followingEventDefinitionID, OtherAction);
		addEventAction(lastEventDefinitionID, OtherAction);
		enableEventAction(deletingEventDefinitionID);
		enableEventAction(lastEventDefinitionID);

		eventActionService.executeAction(deletingEventDefinitionID);

		CHECK(ServiceTests::count() == 0);
		CHECK(eventActionService.eventActionDefinitionMap.count(followingEventDefinitionID) == 0);
		CHECK(eventActionService.eventActionDefinitionMap.size() == 2);

		ServiceTests::reset();
	}

	SECTION("Action: Delete all event-action definitions") {
		const EventDefinitionId deletingEventDefinitionID = 20;
		const EventDefinitionId otherEventDefinitionID = 21;
		const Message OtherAction(TestService::ServiceType, TestService::MessageType::AreYouAliveTest, Message::TC, ApplicationId);
		const Message DeleteAllDefinitions(EventActionService::ServiceType, EventActionService::MessageType::DeleteAllEventAction, Message::TC, ApplicationId);

		addEventAction(deletingEventDefinitionID, DeleteAllDefinitions);
		addEventAction(otherEventDefinitionID, OtherAction);
		enableEventAction(deletingEventDefinitionID);
		enableEventAction(otherEventDefinitionID);

		eventActionService.executeAction(deletingEventDefinitionID);

		CHECK(ServiceTests::count() == 0);
		CHECK(eventActionService.eventActionDefinitionMap.empty());

		ServiceTests::reset();
	}

	SECTION("Action: Disable event-action definition") {
		constexpr EventDefinitionId DefinitionID = 15;
		Message messageToBeExecuted(EventActionService::ServiceType, EventActionService::MessageType::DisableEventAction, Message::TC, ApplicationId);
		messageToBeExecuted.appendUint8(SingleDefinition);
		messageToBeExecuted.append<ApplicationProcessId>(EventApplicationID);
		messageToBeExecuted.append<EventDefinitionId>(DefinitionID);
		addEventAction(DefinitionID, messageToBeExecuted);
		enableEventAction(DefinitionID);
		const auto Definition = eventActionService.eventActionDefinitionMap.find(DefinitionID);
		REQUIRE(Definition != eventActionService.eventActionDefinitionMap.end());
		CHECK(Definition->second.enabled);

		Message enableFunction(EventActionService::ServiceType, EventActionService::MessageType::EnableEventActionFunction, Message::TC, 0);
		eventActionService.enableEventActionFunction(enableFunction);
		REQUIRE(eventActionService.getEventActionFunctionStatus());

		eventActionService.executeAction(DefinitionID);

		CHECK(!Definition->second.enabled);
		CHECK(ServiceTests::countErrors() == 0);

		ServiceTests::reset();
	}

	SECTION("Action: Add event-action definition") {
		constexpr EventDefinitionId AddingEventDefinitionID = 9;
		constexpr EventDefinitionId AddedEventDefinitionID = 74;
		const Message AddedAction(TestService::ServiceType, TestService::MessageType::AreYouAliveTest, Message::TC, ApplicationId);
		Message addDefinition(EventActionService::ServiceType, EventActionService::MessageType::AddEventAction, Message::TC, ApplicationId);
		addDefinition.appendUint8(SingleDefinition);
		appendEventAction(addDefinition, EventApplicationID, AddedEventDefinitionID, AddedAction);

		addEventAction(AddingEventDefinitionID, addDefinition);
		enableEventAction(AddingEventDefinitionID);
		REQUIRE(not eventActionService.eventActionDefinitionMap.contains(AddedEventDefinitionID));
		eventActionService.executeAction(AddingEventDefinitionID);

		CHECK(ServiceTests::hasNoErrors());
		auto element = eventActionService.eventActionDefinitionMap.find(AddedEventDefinitionID);
		REQUIRE(element != eventActionService.eventActionDefinitionMap.end());
		CHECK(element->second.applicationID == EventApplicationID);
		CHECK(element->second.eventDefinitionID == AddedEventDefinitionID);
		CHECK(!element->second.enabled);
		CHECK(element->second.request == MessageParser::compose(AddedAction));
	}

	SECTION("Action: ParameterService::ReportParameterValues") {
		constexpr EventDefinitionId DefinitionID = 10;
		Message TCToBeExecuted = Message(ParameterService::ServiceType, ParameterService::MessageType::ReportParameterValues,
		                                 Message::TC, ApplicationId);
		TCToBeExecuted.appendUint16(3);
		TCToBeExecuted.append<ParameterId>(0);
		TCToBeExecuted.append<ParameterId>(1);
		TCToBeExecuted.append<ParameterId>(2);
		addEventAction(DefinitionID, TCToBeExecuted);
		enableEventAction(DefinitionID);

		eventActionService.executeAction(DefinitionID);

		Message report = ServiceTests::get(0);
		CHECK(report.serviceType == ParameterService::ServiceType);
		CHECK(report.messageType == ParameterService::MessageType::ParameterValuesReport);
		CHECK(report.readUint16() == 3);
		CHECK(report.read<ParameterId>() == 0);
		CHECK(report.readUint8() == 3);
		CHECK(report.read<ParameterId>() == 1);
		CHECK(report.readUint16() == 7);
		CHECK(report.read<ParameterId>() == 2);
		CHECK(report.readUint32() == 10);
	}
}

static std::optional<uint8_t> actionFunctionArgument;

static void actionFunction(String<ECSSFunctionMaxArgLength> argument) {
	actionFunctionArgument = argument[0];
}

TEST_CASE("Execute a TC[8,1] action", "[service][st19]") {
	Services.reset();
	constexpr EventDefinitionId DefinitionID = 1;
	constexpr uint8_t Argument = 199;
	const String<ECSSFunctionNameLength> FunctionName("action");
	actionFunctionArgument.reset();
	Services.functionManagement.include(FunctionName, &actionFunction);

	Message action(FunctionManagementService::ServiceType, FunctionManagementService::MessageType::PerformFunction, Message::TC, ApplicationId);
	action.appendFixedString(FunctionName);
	action.appendUint8(Argument);
	addEventAction(DefinitionID, action);
	enableEventAction(DefinitionID);
	eventActionService.executeAction(DefinitionID);

	CHECK(ServiceTests::hasNoErrors());
	CHECK(actionFunctionArgument == Argument);
}

TEST_CASE("A stored action with a damaged CRC is not dispatched", "[service][st19]") {
	if constexpr (ECSSCRCIncluded) {
		constexpr EventDefinitionId DefinitionID = 1;
		constexpr char FlippedBit = 1;
		const Message Action(TestService::ServiceType, TestService::MessageType::AreYouAliveTest, Message::TC, ApplicationId);
		addEventAction(DefinitionID, Action);
		REQUIRE(ServiceTests::hasNoErrors());
		enableEventAction(DefinitionID);
		REQUIRE(ServiceTests::hasNoErrors());

		auto& definitions = Services.eventAction.eventActionDefinitionMap;
		const auto definition = definitions.find(DefinitionID);
		REQUIRE(definition != definitions.end());
		REQUIRE(definition->second.enabled);
		REQUIRE(not definition->second.request.empty());
		definition->second.request.back() ^= FlippedBit;
		Services.eventAction.executeAction(DefinitionID);

		CHECK(ServiceTests::thrownError(ErrorHandler::InvalidCRC));
		CHECK(ServiceTests::countErrors() == SingleError);
		CHECK(ServiceTests::count() == 0);
	}
}
