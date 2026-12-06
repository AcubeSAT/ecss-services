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
	Message addDefinition(EventActionService::ServiceType, EventActionService::MessageType::AddEventAction, Message::TC, 0);
	addDefinition.appendUint8(SingleDefinition);
	appendEventAction(addDefinition, EventApplicationID, eventDefinitionID, action);
	MessageParser::execute(addDefinition);
}

/**
 * Initializes 9 Event Action Definitions with eventDefinitionIDs = {0, 4, 2, 12, 1, 5, 8, 23, 3}
 */
void initializeEventActionDefinitions() {
	Message addDefinitions(EventActionService::ServiceType, EventActionService::MessageType::AddEventAction, Message::TC, 0);
	constexpr uint8_t numberOfEventActionDefinitions = 9;
	ApplicationProcessId applicationIDs[] = {1, 0, 1, 0, 0, 2, 0, 1, 0};
	EventDefinitionId eventDefinitionIDs[] = {0, 4, 2, 12, 1, 5, 8, 23, 3};
	const Message action(TestService::ServiceType, TestService::MessageType::AreYouAliveTest, Message::TC, ApplicationId);
	addDefinitions.appendUint8(numberOfEventActionDefinitions);
	for (auto i = 0; i < numberOfEventActionDefinitions; i++) {
		appendEventAction(addDefinitions, applicationIDs[i], eventDefinitionIDs[i], action);
	}
	MessageParser::execute(addDefinitions);

	REQUIRE(eventActionService.eventActionDefinitionMap.size() == numberOfEventActionDefinitions);
	for (auto i = 0; i < numberOfEventActionDefinitions; i++) {
		REQUIRE(eventActionService.eventActionDefinitionMap.find(eventDefinitionIDs[i]) != eventActionService.eventActionDefinitionMap.end());
	}
}

static void enableEventAction(EventDefinitionId eventDefinitionID) {
	Message enableDefinition(EventActionService::ServiceType, EventActionService::MessageType::EnableEventAction, Message::TC, 0);
	enableDefinition.appendUint8(1);
	enableDefinition.append<ApplicationProcessId>(EventApplicationID);
	enableDefinition.append<EventDefinitionId>(eventDefinitionID);
	MessageParser::execute(enableDefinition);
}

TEST_CASE("Add event-action definitions TC[19,1]", "[service][st19]") {
	SECTION("Add an event-action definition to check if the values are inserted correctly") {
		constexpr EventDefinitionId eventDefinitionID = 2;
		const Message action(TestService::ServiceType, TestService::MessageType::AreYouAliveTest, Message::TC, ApplicationId);
		addEventAction(eventDefinitionID, action);

		auto element = eventActionService.eventActionDefinitionMap.find(eventDefinitionID);
		REQUIRE(element != eventActionService.eventActionDefinitionMap.end());
		CHECK(element->second.applicationID == EventApplicationID);
		CHECK(element->second.eventDefinitionID == eventDefinitionID);
		CHECK(!element->second.enabled);
		CHECK(element->second.request == MessageParser::compose(action));
	}

	SECTION("Adding multiple event-action definitions for different events") {
		Message addDefinitions(EventActionService::ServiceType, EventActionService::MessageType::AddEventAction, Message::TC, 0);
		constexpr uint8_t numberOfEventActionDefinitions = 3;
		ApplicationProcessId applicationIDs[] = {0, 1, 2};
		EventDefinitionId eventDefinitionIDs[] = {3, 5, 4};
		const Message actions[] = {Message(TestService::ServiceType, TestService::MessageType::AreYouAliveTest, Message::TC, ApplicationId),
		                           Message(TestService::ServiceType, TestService::MessageType::OnBoardConnectionTest, Message::TC, ApplicationId),
		                           Message(EventActionService::ServiceType, EventActionService::MessageType::DeleteAllEventAction, Message::TC, ApplicationId)};
		addDefinitions.appendUint8(numberOfEventActionDefinitions);
		for (auto i = 0; i < numberOfEventActionDefinitions; i++) {
			appendEventAction(addDefinitions, applicationIDs[i], eventDefinitionIDs[i], actions[i]);
		}
		MessageParser::execute(addDefinitions);

		for (auto i = 0; i < numberOfEventActionDefinitions; i++) {
			auto element = eventActionService.eventActionDefinitionMap.find(eventDefinitionIDs[i]);
			REQUIRE(element != eventActionService.eventActionDefinitionMap.end());
			CHECK(element->second.applicationID == applicationIDs[i]);
			CHECK(element->second.eventDefinitionID == eventDefinitionIDs[i]);
			CHECK(element->second.request == MessageParser::compose(actions[i]));
			CHECK(!element->second.enabled);
		}

		eventActionService.eventActionDefinitionMap.clear();
		ServiceTests::reset();
	}

	SECTION("Add an event definition ID that already exists") {
		constexpr EventDefinitionId eventDefinitionID = 3;
		constexpr ApplicationProcessId firstApplicationID = 1;
		constexpr ApplicationProcessId secondApplicationID = 6;
		constexpr ApplicationProcessId replacingApplicationID = 3;
		constexpr uint8_t numberOfEventActionDefinitions = 2;
		const Message action(TestService::ServiceType, TestService::MessageType::AreYouAliveTest, Message::TC, ApplicationId);
		const Message replacingAction(TestService::ServiceType, TestService::MessageType::OnBoardConnectionTest, Message::TC, ApplicationId);
		Message addDefinitions(EventActionService::ServiceType, EventActionService::MessageType::AddEventAction, Message::TC, 0);
		addDefinitions.appendUint8(numberOfEventActionDefinitions);
		appendEventAction(addDefinitions, firstApplicationID, eventDefinitionID, action);
		appendEventAction(addDefinitions, secondApplicationID, eventDefinitionID, action);
		MessageParser::execute(addDefinitions);

		addDefinitions.appendUint8(SingleDefinition);
		appendEventAction(addDefinitions, replacingApplicationID, eventDefinitionID, replacingAction);
		MessageParser::execute(addDefinitions);

		auto element = eventActionService.eventActionDefinitionMap.find(eventDefinitionID);
		REQUIRE(element != eventActionService.eventActionDefinitionMap.end());
		CHECK(element->second.applicationID == replacingApplicationID);
		CHECK(element->second.request == MessageParser::compose(replacingAction));


		eventActionService.eventActionDefinitionMap.clear();
		ServiceTests::reset();
	}

	SECTION("Add an event action definition that is already enabled") {
		const EventDefinitionId enabledEventDefinitionID = 3;
		const EventDefinitionId newEventDefinitionID = 4;
		const ApplicationProcessId rejectedApplicationID = 5;
		const ApplicationProcessId newApplicationID = 1;
		const Message action(TestService::ServiceType, TestService::MessageType::AreYouAliveTest, Message::TC, ApplicationId);
		addEventAction(enabledEventDefinitionID, action);
		enableEventAction(enabledEventDefinitionID);

		const Message otherAction(TestService::ServiceType, TestService::MessageType::OnBoardConnectionTest, Message::TC, ApplicationId);
		Message addDefinitions(EventActionService::ServiceType, EventActionService::MessageType::AddEventAction, Message::TC, 0);
		addDefinitions.appendUint8(2);
		appendEventAction(addDefinitions, rejectedApplicationID, enabledEventDefinitionID, otherAction);
		appendEventAction(addDefinitions, newApplicationID, newEventDefinitionID, otherAction);
		MessageParser::execute(addDefinitions);

		CHECK(ServiceTests::thrownError(ErrorHandler::EventActionEnabledError));
		CHECK(ServiceTests::countErrors() == 1);
		CHECK(eventActionService.eventActionDefinitionMap.size() == 2);
		REQUIRE(eventActionService.eventActionDefinitionMap.count(newEventDefinitionID) == 1);
		CHECK(eventActionService.eventActionDefinitionMap.find(newEventDefinitionID)->second.applicationID == newApplicationID);
		CHECK(eventActionService.eventActionDefinitionMap.find(newEventDefinitionID)->second.request == MessageParser::compose(otherAction));

		ServiceTests::reset();
	}

	SECTION("Add an event action definition that is already enabled with a request for another application process") {
		constexpr EventDefinitionId enabledEventDefinitionID = 3;
		constexpr ApplicationProcessId OtherApplicationId = ApplicationId + 1;
		const Message action(TestService::ServiceType, TestService::MessageType::AreYouAliveTest, Message::TC, ApplicationId);
		const Message unexecutableAction(TestService::ServiceType, TestService::MessageType::AreYouAliveTest, Message::TC, OtherApplicationId);
		addEventAction(enabledEventDefinitionID, action);
		enableEventAction(enabledEventDefinitionID);
		addEventAction(enabledEventDefinitionID, unexecutableAction);

		CHECK(ServiceTests::countErrors() == SingleError);
		CHECK(ServiceTests::thrownError(ErrorHandler::EventActionEnabledError));
		REQUIRE(eventActionService.eventActionDefinitionMap.count(enabledEventDefinitionID) == SingleDefinition);
		CHECK(eventActionService.eventActionDefinitionMap.find(enabledEventDefinitionID)->second.request == MessageParser::compose(action));

		ServiceTests::reset();
	}

	SECTION("Add an event-action definition when the eventActionDefinitionMap is full") {
		const Message action(TestService::ServiceType, TestService::MessageType::AreYouAliveTest, Message::TC, ApplicationId);
		for (EventDefinitionId eventDefinitionID = 0; eventDefinitionID < ECSSEventActionStructMapSize; ++eventDefinitionID) {
			addEventAction(eventDefinitionID, action);
		}
		REQUIRE(eventActionService.eventActionDefinitionMap.full());

		const EventDefinitionId newEventDefinitionID = ECSSEventActionStructMapSize;
		const EventDefinitionId otherNewEventDefinitionID = ECSSEventActionStructMapSize + 1;
		Message addDefinitions(EventActionService::ServiceType, EventActionService::MessageType::AddEventAction, Message::TC, 0);
		addDefinitions.appendUint8(2);
		appendEventAction(addDefinitions, EventApplicationID, newEventDefinitionID, action);
		appendEventAction(addDefinitions, EventApplicationID, otherNewEventDefinitionID, action);
		MessageParser::execute(addDefinitions);

		CHECK(ServiceTests::countThrownErrors(ErrorHandler::EventActionDefinitionsMapIsFull) == 2);
		CHECK(ServiceTests::countErrors() == 2);
		eventActionService.eventActionDefinitionMap.clear();
	}

}

TEST_CASE("Add event-action definitions with more instructions than their data holds TC[19,1]", "[service][st19]") {
	Services.reset();
	constexpr EventDefinitionId eventDefinitionID = 1;
	constexpr EventDefinitionId truncatedEventDefinitionID = 2;
	const Message action(TestService::ServiceType, TestService::MessageType::AreYouAliveTest, Message::TC, ApplicationId);
	String<CCSDSMaxMessageSize> truncatedRequest = MessageParser::compose(action);
	Message addDefinitions(EventActionService::ServiceType, EventActionService::MessageType::AddEventAction, Message::TC, 0);

	SECTION("The count of instructions is missing") {}

	SECTION("The count is larger than the number of instructions") {
		constexpr uint8_t numberOfEventActionDefinitions = std::numeric_limits<uint8_t>::max();
		addDefinitions.appendUint8(numberOfEventActionDefinitions);
		appendEventAction(addDefinitions, EventApplicationID, eventDefinitionID, action);
	}

	SECTION("The request of the last instruction runs past the end of the data") {
		constexpr uint8_t numberOfEventActionDefinitions = 2;
		truncatedRequest.pop_back();
		addDefinitions.appendUint8(numberOfEventActionDefinitions);
		appendEventAction(addDefinitions, EventApplicationID, eventDefinitionID, action);
		appendEventAction(addDefinitions, EventApplicationID, truncatedEventDefinitionID, truncatedRequest);
	}

	SECTION("The last instruction ends inside the primary header of its request") {
		constexpr uint8_t numberOfEventActionDefinitions = 2;
		truncatedRequest.resize(CCSDSPrimaryHeaderSize - 1);
		addDefinitions.appendUint8(numberOfEventActionDefinitions);
		appendEventAction(addDefinitions, EventApplicationID, eventDefinitionID, action);
		appendEventAction(addDefinitions, EventApplicationID, truncatedEventDefinitionID, truncatedRequest);
	}

	MessageParser::execute(addDefinitions);
	CHECK(ServiceTests::countErrors() == SingleError);
	CHECK(ServiceTests::thrownError(ErrorHandler::MessageTooShort));
	CHECK(eventActionService.eventActionDefinitionMap.empty());
}

TEST_CASE("Add event-action definitions with a request that cannot be executed TC[19,1]", "[service][st19]") {
	Services.reset();
	constexpr EventDefinitionId rejectedEventDefinitionID = 1;
	constexpr EventDefinitionId eventDefinitionID = 2;
	constexpr ApplicationProcessId otherApplicationId = ApplicationId + 1;
	constexpr uint8_t numberOfEventActionDefinitions = 2;
	const Message action(TestService::ServiceType, TestService::MessageType::AreYouAliveTest, Message::TC, ApplicationId);
	const Message existingAction(TestService::ServiceType, TestService::MessageType::OnBoardConnectionTest, Message::TC, ApplicationId);
	addEventAction(rejectedEventDefinitionID, existingAction);
	Message unexecutableAction;

	SECTION("Addressed to another application process") {
		unexecutableAction = Message(TestService::ServiceType, TestService::MessageType::AreYouAliveTest, Message::TC, otherApplicationId);
	}

	SECTION("Telemetry packet") {
		unexecutableAction = Message(TestService::ServiceType, TestService::MessageType::AreYouAliveTest, Message::TM, ApplicationId);
	}

	Message addDefinitions(EventActionService::ServiceType, EventActionService::MessageType::AddEventAction, Message::TC, 0);
	addDefinitions.appendUint8(numberOfEventActionDefinitions);
	appendEventAction(addDefinitions, EventApplicationID, rejectedEventDefinitionID, unexecutableAction);
	appendEventAction(addDefinitions, EventApplicationID, eventDefinitionID, action);
	MessageParser::execute(addDefinitions);

	CHECK(ServiceTests::countErrors() == SingleError);
	CHECK(ServiceTests::thrownError(ErrorHandler::InstructionExecutionStartError));
	CHECK(eventActionService.eventActionDefinitionMap.size() == numberOfEventActionDefinitions);
	REQUIRE(eventActionService.eventActionDefinitionMap.count(rejectedEventDefinitionID) == SingleDefinition);
	CHECK(eventActionService.eventActionDefinitionMap.find(rejectedEventDefinitionID)->second.request == MessageParser::compose(existingAction));
	REQUIRE(eventActionService.eventActionDefinitionMap.count(eventDefinitionID) == SingleDefinition);
	CHECK(eventActionService.eventActionDefinitionMap.find(eventDefinitionID)->second.request == MessageParser::compose(action));
}

TEST_CASE("Add event-action definitions with a request that fails to parse TC[19,1]", "[service][st19]") {
	Services.reset();
	constexpr EventDefinitionId rejectedEventDefinitionID = 1;
	constexpr EventDefinitionId eventDefinitionID = 2;
	constexpr uint8_t numberOfEventActionDefinitions = 2;
	constexpr char unsupportedPUSVersion = 0;
	const Message action(TestService::ServiceType, TestService::MessageType::AreYouAliveTest, Message::TC, ApplicationId);
	String<CCSDSMaxMessageSize> unparsableRequest = MessageParser::compose(action);

	SECTION("The PUS version of the request is not 2") {
		unparsableRequest[CCSDSPrimaryHeaderSize] = unsupportedPUSVersion;
	}

	SECTION("The request is a telemetry packet whose PUS version is not 2") {
		unparsableRequest = MessageParser::compose(Message(TestService::ServiceType, TestService::MessageType::AreYouAliveTest, Message::TM, ApplicationId));
		unparsableRequest[CCSDSPrimaryHeaderSize] = unsupportedPUSVersion;
	}

	if constexpr (ECSSCRCIncluded) {
		unparsableRequest.resize(unparsableRequest.size() - CRCHelper::CRCField);
		const uint16_t crc = CRCHelper::calculateCRC(reinterpret_cast<const uint8_t*>(unparsableRequest.data()), unparsableRequest.size());
		unparsableRequest.push_back(static_cast<char>(crc >> std::numeric_limits<uint8_t>::digits));
		unparsableRequest.push_back(static_cast<char>(crc));
	}

	Message addDefinitions(EventActionService::ServiceType, EventActionService::MessageType::AddEventAction, Message::TC, 0);
	addDefinitions.appendUint8(numberOfEventActionDefinitions);
	appendEventAction(addDefinitions, EventApplicationID, rejectedEventDefinitionID, unparsableRequest);
	appendEventAction(addDefinitions, EventApplicationID, eventDefinitionID, action);
	MessageParser::execute(addDefinitions);

	CHECK(ServiceTests::countErrors() == SingleError);
	CHECK(ServiceTests::thrownError(ErrorHandler::InstructionExecutionStartError));
	CHECK(eventActionService.eventActionDefinitionMap.size() == SingleDefinition);
	CHECK(eventActionService.eventActionDefinitionMap.count(eventDefinitionID) == SingleDefinition);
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
	constexpr EventDefinitionId eventDefinitionID = 1;
	constexpr uint8_t requestByte = 0xAB;
	Message action(TestService::ServiceType, TestService::MessageType::AreYouAliveTest, Message::TC, ApplicationId);
	const uint16_t largestDataSize = ECSSTCRequestStringSize - MessageParser::compose(action).size();
	while (action.dataSize < largestDataSize) {
		action.appendUint8(requestByte);
	}

	SECTION("The largest request") {
		addEventAction(eventDefinitionID, action);

		CHECK(ServiceTests::hasNoErrors());
		REQUIRE(eventActionService.eventActionDefinitionMap.count(eventDefinitionID) == SingleDefinition);
		CHECK(eventActionService.eventActionDefinitionMap.find(eventDefinitionID)->second.request == MessageParser::compose(action));
	}

	SECTION("One byte larger than the largest request") {
		action.appendUint8(requestByte);
		addEventAction(eventDefinitionID, action);

		CHECK(ServiceTests::countErrors() == SingleError);
		CHECK(ServiceTests::thrownError(ErrorHandler::InstructionExecutionStartError));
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
	constexpr ApplicationProcessId applicationID = 1;
	constexpr EventDefinitionId enabledEventDefinitionID = 0;
	constexpr EventDefinitionId disabledEventDefinitionID = 2;
	constexpr uint8_t numberOfEventActionDefinitions = 2;
	const Message action(TestService::ServiceType, TestService::MessageType::AreYouAliveTest, Message::TC, ApplicationId);
	Message addDefinitions(EventActionService::ServiceType, EventActionService::MessageType::AddEventAction, Message::TC, 0);
	addDefinitions.appendUint8(numberOfEventActionDefinitions);
	appendEventAction(addDefinitions, applicationID, enabledEventDefinitionID, action);
	appendEventAction(addDefinitions, applicationID, disabledEventDefinitionID, action);
	MessageParser::execute(addDefinitions);

	Message enableDefinition(EventActionService::ServiceType, EventActionService::MessageType::EnableEventAction, Message::TC,
	                         0);
	enableDefinition.appendUint8(SingleDefinition);
	enableDefinition.append<ApplicationProcessId>(applicationID);
	enableDefinition.append<EventDefinitionId>(enabledEventDefinitionID);
	MessageParser::execute(enableDefinition);

	eventActionService.eventActionStatusReport();
	REQUIRE(ServiceTests::hasOneMessage());

	Message report = ServiceTests::get(0);
	CHECK(report.readUint16() == numberOfEventActionDefinitions);
	CHECK(report.read<ApplicationProcessId>() == applicationID);
	CHECK(report.read<EventDefinitionId>() == enabledEventDefinitionID);
	CHECK(report.readBoolean());
	CHECK(report.read<ApplicationProcessId>() == applicationID);
	CHECK(report.read<EventDefinitionId>() == disabledEventDefinitionID);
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
		const Message otherAction(TestService::ServiceType, TestService::MessageType::AreYouAliveTest, Message::TC, ApplicationId);
		Message deleteDefinition(EventActionService::ServiceType, EventActionService::MessageType::DeleteEventAction, Message::TC, ApplicationId);
		deleteDefinition.appendUint8(1);
		deleteDefinition.append<ApplicationProcessId>(EventApplicationID);
		deleteDefinition.append<EventDefinitionId>(followingEventDefinitionID);

		addEventAction(deletingEventDefinitionID, deleteDefinition);
		addEventAction(followingEventDefinitionID, otherAction);
		addEventAction(lastEventDefinitionID, otherAction);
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
		const Message otherAction(TestService::ServiceType, TestService::MessageType::AreYouAliveTest, Message::TC, ApplicationId);
		const Message deleteAllDefinitions(EventActionService::ServiceType, EventActionService::MessageType::DeleteAllEventAction, Message::TC, ApplicationId);

		addEventAction(deletingEventDefinitionID, deleteAllDefinitions);
		addEventAction(otherEventDefinitionID, otherAction);
		enableEventAction(deletingEventDefinitionID);
		enableEventAction(otherEventDefinitionID);

		eventActionService.executeAction(deletingEventDefinitionID);

		CHECK(ServiceTests::count() == 0);
		CHECK(eventActionService.eventActionDefinitionMap.empty());

		ServiceTests::reset();
	}

	SECTION("Action: Disable event-action definition") {
		constexpr EventDefinitionId eventDefinitionID = 15;
		Message messageToBeExecuted(EventActionService::ServiceType, EventActionService::MessageType::DisableEventAction, Message::TC, ApplicationId);
		messageToBeExecuted.appendUint8(SingleDefinition);
		messageToBeExecuted.append<ApplicationProcessId>(EventApplicationID);
		messageToBeExecuted.append<EventDefinitionId>(eventDefinitionID);
		addEventAction(eventDefinitionID, messageToBeExecuted);
		enableEventAction(eventDefinitionID);
		const auto definition = eventActionService.eventActionDefinitionMap.find(eventDefinitionID);
		REQUIRE(definition != eventActionService.eventActionDefinitionMap.end());
		CHECK(definition->second.enabled);

		Message enableFunction(EventActionService::ServiceType, EventActionService::MessageType::EnableEventActionFunction, Message::TC, 0);
		eventActionService.enableEventActionFunction(enableFunction);
		REQUIRE(eventActionService.getEventActionFunctionStatus());

		eventActionService.executeAction(eventDefinitionID);

		CHECK(!definition->second.enabled);
		CHECK(ServiceTests::countErrors() == 0);

		ServiceTests::reset();
	}

	SECTION("Action: Add event-action definition") {
		constexpr EventDefinitionId addingEventDefinitionID = 9;
		constexpr EventDefinitionId addedEventDefinitionID = 74;
		const Message addedAction(TestService::ServiceType, TestService::MessageType::AreYouAliveTest, Message::TC, ApplicationId);
		Message addDefinition(EventActionService::ServiceType, EventActionService::MessageType::AddEventAction, Message::TC, ApplicationId);
		addDefinition.appendUint8(SingleDefinition);
		appendEventAction(addDefinition, EventApplicationID, addedEventDefinitionID, addedAction);

		addEventAction(addingEventDefinitionID, addDefinition);
		enableEventAction(addingEventDefinitionID);
		eventActionService.executeAction(addingEventDefinitionID);

		CHECK(ServiceTests::hasNoErrors());
		auto element = eventActionService.eventActionDefinitionMap.find(addedEventDefinitionID);
		REQUIRE(element != eventActionService.eventActionDefinitionMap.end());
		CHECK(element->second.applicationID == EventApplicationID);
		CHECK(element->second.eventDefinitionID == addedEventDefinitionID);
		CHECK(!element->second.enabled);
		CHECK(element->second.request == MessageParser::compose(addedAction));
	}

	SECTION("Action: ParameterService::ReportParameterValues") {
		constexpr EventDefinitionId eventDefinitionID = 10;
		Message TCToBeExecuted = Message(ParameterService::ServiceType, ParameterService::MessageType::ReportParameterValues,
		                                 Message::TC, ApplicationId);
		TCToBeExecuted.appendUint16(3);
		TCToBeExecuted.append<ParameterId>(0);
		TCToBeExecuted.append<ParameterId>(1);
		TCToBeExecuted.append<ParameterId>(2);
		addEventAction(eventDefinitionID, TCToBeExecuted);
		enableEventAction(eventDefinitionID);

		eventActionService.executeAction(eventDefinitionID);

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
	constexpr EventDefinitionId eventDefinitionID = 1;
	constexpr uint8_t argument = 199;
	const String<ECSSFunctionNameLength> functionName("action");
	actionFunctionArgument.reset();
	Services.functionManagement.include(functionName, &actionFunction);

	Message action(FunctionManagementService::ServiceType, FunctionManagementService::MessageType::PerformFunction, Message::TC, ApplicationId);
	action.appendFixedString(functionName);
	action.appendUint8(argument);
	addEventAction(eventDefinitionID, action);
	enableEventAction(eventDefinitionID);
	eventActionService.executeAction(eventDefinitionID);

	CHECK(ServiceTests::hasNoErrors());
	CHECK(actionFunctionArgument == argument);
}
