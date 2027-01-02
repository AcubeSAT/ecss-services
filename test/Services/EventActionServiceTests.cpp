#include <Message.hpp>
#include <ServicePool.hpp>
#include <Services/EventActionService.hpp>
#include <catch2/catch_all.hpp>
#include <etl/String.hpp>
#include <optional>
#include "ServiceTests.hpp"

static constexpr ApplicationProcessId EventApplicationID = 0;
static constexpr uint8_t SingleDefinition = 1;
static constexpr uint64_t SingleError = 1;
static constexpr ApplicationProcessId OtherApplicationId = ApplicationId + 1;
static constexpr bool DefinitionEnabled = true;
static constexpr bool DefinitionDisabled = false;

static void executeSuccessfully(Message& message) {
	MessageParser::execute(message);
	REQUIRE(ServiceTests::hasNoErrors());
}

static void checkEventActionPresent(ApplicationProcessId applicationID, EventDefinitionId eventDefinitionID, const Message& action, bool enabled) {
	const auto& definitions = Services.eventAction.eventActionDefinitionMap;
	const auto definition = definitions.find(eventDefinitionID);
	REQUIRE(definition != definitions.end());
	CHECK(definition->second.applicationID == applicationID);
	CHECK(definition->second.eventDefinitionID == eventDefinitionID);
	CHECK(definition->second.request == MessageParser::compose(action));
	CHECK(definition->second.enabled == enabled);
}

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

static Message makeAddEventActionRequest(EventDefinitionId eventDefinitionID, const Message& action) {
	Message addDefinition(EventActionService::ServiceType, EventActionService::MessageType::AddEventAction, Message::TC, ApplicationId);
	addDefinition.appendUint8(SingleDefinition);
	appendEventAction(addDefinition, EventApplicationID, eventDefinitionID, action);
	return addDefinition;
}

static void addEventAction(EventDefinitionId eventDefinitionID, const Message& action) {
	Message request = makeAddEventActionRequest(eventDefinitionID, action);
	executeSuccessfully(request);
}

/**
 * Initializes 9 Event Action Definitions with eventDefinitionIDs = {0, 4, 2, 12, 1, 5, 8, 23, 3}
 */
static void initializeEventActionDefinitions() {
	ServiceTests::reset();
	Message addDefinitions(EventActionService::ServiceType, EventActionService::MessageType::AddEventAction, Message::TC, ApplicationId);
	constexpr uint8_t DefinitionCount = 9;
	ApplicationProcessId applicationIDs[DefinitionCount] = {1, 0, 1, 0, 0, 2, 0, 1, 0};
	EventDefinitionId eventDefinitionIDs[DefinitionCount] = {0, 4, 2, 12, 1, 5, 8, 23, 3};
	const Message Action(TestService::ServiceType, TestService::MessageType::AreYouAliveTest, Message::TC, ApplicationId);
	addDefinitions.appendUint8(DefinitionCount);
	for (auto i = 0; i < DefinitionCount; i++) {
		appendEventAction(addDefinitions, applicationIDs[i], eventDefinitionIDs[i], Action);
	}
	executeSuccessfully(addDefinitions);

	REQUIRE(Services.eventAction.eventActionDefinitionMap.size() == DefinitionCount);
	for (auto i = 0; i < DefinitionCount; i++) {
		checkEventActionPresent(applicationIDs[i], eventDefinitionIDs[i], Action, DefinitionDisabled);
	}
}

static void enableEventAction(EventDefinitionId eventDefinitionID, ApplicationProcessId applicationID = EventApplicationID) {
	Message enableDefinition(EventActionService::ServiceType, EventActionService::MessageType::EnableEventAction, Message::TC, ApplicationId);
	enableDefinition.appendUint8(SingleDefinition);
	enableDefinition.append<ApplicationProcessId>(applicationID);
	enableDefinition.append<EventDefinitionId>(eventDefinitionID);
	executeSuccessfully(enableDefinition);
}

TEST_CASE("Reset event-action without changing event reporting or telemetry counters", "[service][st19]") {
	const Message Action(TestService::ServiceType, TestService::MessageType::AreYouAliveTest, Message::TC, ApplicationId);
	addEventAction(EventReportService::MCUStart, Action);
	auto& eventAction = Services.eventAction;
	REQUIRE(eventAction.eventActionDefinitionMap.size() == SingleDefinition);
	eventAction.setEventActionFunctionStatus(false);
	Services.eventReport.disableAllEvents();
	eventAction.eventActionStatusReport();
	REQUIRE(ServiceTests::hasOneMessage());

	Services.resetService(&ServicePool::eventAction);

	CHECK(eventAction.eventActionDefinitionMap.empty());
	CHECK(eventAction.getEventActionFunctionStatus());
	CHECK(Services.eventReport.getStateOfEvents().none());

	eventAction.eventActionStatusReport();
	REQUIRE(ServiceTests::count() == 2);
	CHECK(ServiceTests::get(1).messageTypeCounter == 1);
	CHECK(ServiceTests::get(1).packetSequenceCount == 1);
}

TEST_CASE("Keep enabled event actions when resetting event reporting", "[service][st05][st19]") {
	const Message DisableAction(EventActionService::ServiceType, EventActionService::MessageType::DisableEventActionFunction,
	                            Message::TC, ApplicationId);
	addEventAction(EventReportService::MCUStart, DisableAction);
	enableEventAction(EventReportService::MCUStart);
	Services.eventReport.disableAllEvents();

	Services.resetService(&ServicePool::eventReport);

	REQUIRE(Services.eventAction.getEventActionFunctionStatus());
	Services.eventReport.highSeverityAnomalyReport(EventReportService::MCUStart, "");
	REQUIRE(ServiceTests::hasOneMessage());
	CHECK(ServiceTests::get(0).serviceType == EventReportService::ServiceType);
	CHECK(ServiceTests::get(0).messageType == EventReportService::MessageType::HighSeverityAnomalyReport);
	CHECK_FALSE(Services.eventAction.getEventActionFunctionStatus());
}

TEST_CASE("Add event-action definitions TC[19,1]", "[service][st19]") {
	ServiceTests::reset();
	SECTION("Add an event-action definition to check if the values are inserted correctly") {
		constexpr EventDefinitionId DefinitionID = 2;
		const Message Action(TestService::ServiceType, TestService::MessageType::AreYouAliveTest, Message::TC, ApplicationId);
		addEventAction(DefinitionID, Action);
		checkEventActionPresent(EventApplicationID, DefinitionID, Action, DefinitionDisabled);
	}

	SECTION("Adding multiple event-action definitions for different events") {
		Message addDefinitions(EventActionService::ServiceType, EventActionService::MessageType::AddEventAction, Message::TC, ApplicationId);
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
		executeSuccessfully(addDefinitions);

		for (auto i = 0; i < DefinitionCount; i++) {
			checkEventActionPresent(applicationIDs[i], eventDefinitionIDs[i], Actions[i], DefinitionDisabled);
		}
	}

	SECTION("Add an event definition ID that already exists") {
		constexpr EventDefinitionId DefinitionID = 3;
		constexpr ApplicationProcessId FirstApplicationID = 1;
		constexpr ApplicationProcessId SecondApplicationID = 6;
		constexpr ApplicationProcessId ReplacingApplicationID = 3;
		constexpr uint8_t DefinitionCount = 2;
		const Message Action(TestService::ServiceType, TestService::MessageType::AreYouAliveTest, Message::TC, ApplicationId);
		const Message ReplacingAction(TestService::ServiceType, TestService::MessageType::OnBoardConnectionTest, Message::TC, ApplicationId);
		Message addDefinitions(EventActionService::ServiceType, EventActionService::MessageType::AddEventAction, Message::TC, ApplicationId);
		addDefinitions.appendUint8(DefinitionCount);
		appendEventAction(addDefinitions, FirstApplicationID, DefinitionID, Action);
		appendEventAction(addDefinitions, SecondApplicationID, DefinitionID, Action);
		executeSuccessfully(addDefinitions);
		REQUIRE(Services.eventAction.eventActionDefinitionMap.size() == SingleDefinition);
		checkEventActionPresent(SecondApplicationID, DefinitionID, Action, DefinitionDisabled);

		Message replaceDefinition(EventActionService::ServiceType, EventActionService::MessageType::AddEventAction, Message::TC, ApplicationId);
		replaceDefinition.appendUint8(SingleDefinition);
		appendEventAction(replaceDefinition, ReplacingApplicationID, DefinitionID, ReplacingAction);
		executeSuccessfully(replaceDefinition);
		REQUIRE(Services.eventAction.eventActionDefinitionMap.size() == SingleDefinition);
		checkEventActionPresent(ReplacingApplicationID, DefinitionID, ReplacingAction, DefinitionDisabled);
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
		Message addDefinitions(EventActionService::ServiceType, EventActionService::MessageType::AddEventAction, Message::TC, ApplicationId);
		addDefinitions.appendUint8(DefinitionCount);
		appendEventAction(addDefinitions, rejectedApplicationID, enabledEventDefinitionID, OtherAction);
		appendEventAction(addDefinitions, newApplicationID, newEventDefinitionID, OtherAction);
		MessageParser::execute(addDefinitions);

		CHECK(ServiceTests::thrownError(ErrorHandler::EventActionEnabledError));
		CHECK(ServiceTests::countErrors() == SingleError);
		CHECK(Services.eventAction.eventActionDefinitionMap.size() == DefinitionCount);
		checkEventActionPresent(EventApplicationID, enabledEventDefinitionID, Action, DefinitionEnabled);
		checkEventActionPresent(newApplicationID, newEventDefinitionID, OtherAction, DefinitionDisabled);
	}

	SECTION("Add an event action definition that is already enabled with a request for another application process") {
		constexpr EventDefinitionId EnabledEventDefinitionID = 3;
		const Message Action(TestService::ServiceType, TestService::MessageType::AreYouAliveTest, Message::TC, ApplicationId);
		const Message OtherApplicationAction(TestService::ServiceType, TestService::MessageType::AreYouAliveTest, Message::TC, OtherApplicationId);
		addEventAction(EnabledEventDefinitionID, Action);
		enableEventAction(EnabledEventDefinitionID);
		Message request = makeAddEventActionRequest(EnabledEventDefinitionID, OtherApplicationAction);
		MessageParser::execute(request);

		CHECK(ServiceTests::countErrors() == SingleError);
		CHECK(ServiceTests::thrownError(ErrorHandler::EventActionEnabledError));
		checkEventActionPresent(EventApplicationID, EnabledEventDefinitionID, Action, DefinitionEnabled);
	}

	SECTION("Add an event-action definition when the eventActionDefinitionMap is full") {
		const Message Action(TestService::ServiceType, TestService::MessageType::AreYouAliveTest, Message::TC, ApplicationId);
		for (EventDefinitionId eventDefinitionID = 0; eventDefinitionID < ECSSEventActionStructMapSize; ++eventDefinitionID) {
			addEventAction(eventDefinitionID, Action);
		}
		REQUIRE(Services.eventAction.eventActionDefinitionMap.full());

		const EventDefinitionId newEventDefinitionID = ECSSEventActionStructMapSize;
		const EventDefinitionId otherNewEventDefinitionID = ECSSEventActionStructMapSize + 1;
		constexpr uint8_t NewDefinitionCount = 2;
		constexpr EventDefinitionId ReplacedEventDefinitionID = 0;
		const Message ReplacingAction(TestService::ServiceType, TestService::MessageType::OnBoardConnectionTest, Message::TC, ApplicationId);
		Message addDefinitions(EventActionService::ServiceType, EventActionService::MessageType::AddEventAction, Message::TC, ApplicationId);
		addDefinitions.appendUint8(NewDefinitionCount + SingleDefinition);
		appendEventAction(addDefinitions, EventApplicationID, newEventDefinitionID, Action);
		appendEventAction(addDefinitions, EventApplicationID, otherNewEventDefinitionID, Action);
		appendEventAction(addDefinitions, EventApplicationID, ReplacedEventDefinitionID, ReplacingAction);
		MessageParser::execute(addDefinitions);

		CHECK(ServiceTests::countThrownErrors(ErrorHandler::EventActionDefinitionsMapIsFull) == NewDefinitionCount);
		CHECK(ServiceTests::countErrors() == NewDefinitionCount);
		CHECK(Services.eventAction.eventActionDefinitionMap.full());
		checkEventActionPresent(EventApplicationID, ReplacedEventDefinitionID, ReplacingAction, DefinitionDisabled);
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
		CHECK(Services.eventAction.eventActionDefinitionMap.empty());
	}

	SECTION("The count is larger than the number of instructions") {
		addDefinitions.appendUint8(DefinitionCount);
		appendEventAction(addDefinitions, EventApplicationID, DefinitionID, Action);
		MessageParser::execute(addDefinitions);

		CHECK(ServiceTests::countErrors() == SingleError);
		CHECK(ServiceTests::thrownError(ErrorHandler::MessageTooShort));
		CHECK(Services.eventAction.eventActionDefinitionMap.empty());
	}

	SECTION("The request of the last instruction runs past the end of the data") {
		truncatedRequest.pop_back();
		addDefinitions.appendUint8(DefinitionCount);
		appendEventAction(addDefinitions, EventApplicationID, DefinitionID, Action);
		appendEventAction(addDefinitions, EventApplicationID, TruncatedEventDefinitionID, truncatedRequest);
		MessageParser::execute(addDefinitions);

		CHECK(ServiceTests::countErrors() == SingleError);
		CHECK(ServiceTests::thrownError(ErrorHandler::MessageTooShort));
		CHECK(Services.eventAction.eventActionDefinitionMap.empty());
	}

	SECTION("The last instruction ends inside the primary header of its request") {
		truncatedRequest.resize(CCSDSPrimaryHeaderSize - 1);
		addDefinitions.appendUint8(DefinitionCount);
		appendEventAction(addDefinitions, EventApplicationID, DefinitionID, Action);
		appendEventAction(addDefinitions, EventApplicationID, TruncatedEventDefinitionID, truncatedRequest);
		MessageParser::execute(addDefinitions);

		CHECK(ServiceTests::countErrors() == SingleError);
		CHECK(ServiceTests::thrownError(ErrorHandler::MessageTooShort));
		CHECK(Services.eventAction.eventActionDefinitionMap.empty());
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
	CHECK(Services.eventAction.eventActionDefinitionMap.size() == DefinitionCount);
	checkEventActionPresent(EventApplicationID, RejectedEventDefinitionID, ExistingAction, DefinitionDisabled);
	checkEventActionPresent(EventApplicationID, DefinitionID, Action, DefinitionDisabled);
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
		CHECK(Services.eventAction.eventActionDefinitionMap.size() == SingleDefinition);
		checkEventActionPresent(EventApplicationID, DefinitionID, Action, DefinitionDisabled);
	}

	SECTION("The request is a telemetry packet") {
		appendEventAction(addDefinitions, EventApplicationID, RejectedEventDefinitionID, Telemetry);
		appendEventAction(addDefinitions, EventApplicationID, DefinitionID, Action);
		MessageParser::execute(addDefinitions);

		CHECK(ServiceTests::countErrors() == SingleError);
		CHECK(ServiceTests::thrownError(ErrorHandler::InvalidEventActionRequest));
		CHECK(Services.eventAction.eventActionDefinitionMap.size() == SingleDefinition);
		checkEventActionPresent(EventApplicationID, DefinitionID, Action, DefinitionDisabled);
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
		CHECK(Services.eventAction.eventActionDefinitionMap.size() == SingleDefinition);
		checkEventActionPresent(EventApplicationID, DefinitionID, Action, DefinitionDisabled);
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
			CHECK(Services.eventAction.eventActionDefinitionMap.size() == SingleDefinition);
			checkEventActionPresent(EventApplicationID, DefinitionID, Action, DefinitionDisabled);
		}
	}
}

TEST_CASE("Add an event-action definition whose request is of a type this build doesn't execute TC[19,1]", "[service][st19]") {
	Services.reset();
	constexpr EventDefinitionId DefinitionID = 1;
	const Message ReportTypeAction(TestService::ServiceType, TestService::MessageType::AreYouAliveTestReport, Message::TC, ApplicationId);
	addEventAction(DefinitionID, ReportTypeAction);
	REQUIRE(ServiceTests::count() == 0);
	checkEventActionPresent(EventApplicationID, DefinitionID, ReportTypeAction, DefinitionDisabled);

	enableEventAction(DefinitionID);
	Services.eventAction.executeAction(DefinitionID);
	REQUIRE(ServiceTests::countErrors() == SingleError);
	CHECK(ServiceTests::thrownError(ErrorHandler::OtherMessageType));
	CHECK(ServiceTests::count() == 0);
}

TEST_CASE("Add event-action definitions with a request larger than a definition can hold TC[19,1]", "[service][st19]") {
	Services.reset();
	constexpr EventDefinitionId DefinitionID = 1;
	constexpr uint8_t RequestByte = 0xAB;
	Message action(TestService::ServiceType, TestService::MessageType::AreYouAliveTest, Message::TC, ApplicationId);
	const auto EmptyRequestSize = MessageParser::compose(action).size();
	REQUIRE(ECSSTCRequestStringSize >= EmptyRequestSize);
	const auto LargestDataSize = ECSSTCRequestStringSize - EmptyRequestSize;
	while (action.dataSize < LargestDataSize) {
		action.appendUint8(RequestByte);
	}

	SECTION("The largest request") {
		addEventAction(DefinitionID, action);
		checkEventActionPresent(EventApplicationID, DefinitionID, action, DefinitionDisabled);
	}

	SECTION("One byte larger than the largest request") {
		action.appendUint8(RequestByte);
		Message request = makeAddEventActionRequest(DefinitionID, action);
		MessageParser::execute(request);

		CHECK(ServiceTests::countErrors() == SingleError);
		CHECK(ServiceTests::thrownError(ErrorHandler::EventActionRequestTooLarge));
		CHECK(Services.eventAction.eventActionDefinitionMap.empty());
	}
}

TEST_CASE("Enable event-action definitions TC[19,4]", "[service][st19]") {
	initializeEventActionDefinitions();

	SECTION("Simple enable some event-action definitions") {
		auto element = Services.eventAction.eventActionDefinitionMap.find(4);
		REQUIRE(!element->second.enabled);
		REQUIRE(!Services.eventAction.eventActionDefinitionMap.find(1)->second.enabled);

		Message enableDefinitions(EventActionService::ServiceType, EventActionService::MessageType::EnableEventAction, Message::TC, ApplicationId);
		enableDefinitions.appendUint8(3);
		enableDefinitions.append<ApplicationProcessId>(0);
		enableDefinitions.append<EventDefinitionId>(4);
		enableDefinitions.append<ApplicationProcessId>(1);
		enableDefinitions.append<EventDefinitionId>(2);
		enableDefinitions.append<ApplicationProcessId>(0);
		enableDefinitions.append<EventDefinitionId>(1);
		executeSuccessfully(enableDefinitions);

		CHECK(element->second.enabled);
		CHECK(Services.eventAction.eventActionDefinitionMap.find(1)->second.enabled);
	}

	SECTION("Trying to enable an unknown definition") {
		Message enableDefinition(EventActionService::ServiceType, EventActionService::MessageType::EnableEventAction, Message::TC, ApplicationId);
		enableDefinition.appendUint8(1);
		enableDefinition.append<ApplicationProcessId>(1);
		enableDefinition.append<EventDefinitionId>(7);
		MessageParser::execute(enableDefinition);

		CHECK(ServiceTests::thrownError(ErrorHandler::EventActionUnknownEventActionDefinitionError));
		CHECK(ServiceTests::countErrors() == 1);
	}

	SECTION("Trying to enable an existing event-action definition with the wrong event definition ID") {
		Message enableDefinitions(EventActionService::ServiceType, EventActionService::MessageType::EnableEventAction, Message::TC, ApplicationId);
		enableDefinitions.appendUint8(2);
		enableDefinitions.append<ApplicationProcessId>(1);
		enableDefinitions.append<EventDefinitionId>(4);
		enableDefinitions.append<ApplicationProcessId>(1);
		enableDefinitions.append<EventDefinitionId>(3);
		MessageParser::execute(enableDefinitions);

		CHECK(ServiceTests::thrownError(ErrorHandler::EventActionUnknownEventActionDefinitionError));
		CHECK(ServiceTests::countErrors() == 2);
	}

	SECTION("Enable all event action definitions") {
		Message enableAllDefinitions(EventActionService::ServiceType, EventActionService::MessageType::EnableEventAction, Message::TC, ApplicationId);
		enableAllDefinitions.appendUint8(0);
		executeSuccessfully(enableAllDefinitions);

		for (const auto& iterator: Services.eventAction.eventActionDefinitionMap) {
			CHECK(iterator.second.enabled);
		}
	}
}

TEST_CASE("Delete event-action definitions TC[19,2]", "[service][st19]") {
	initializeEventActionDefinitions();

	SECTION("Delete an event-action definition") {
		Message deleteDefinition(EventActionService::ServiceType, EventActionService::MessageType::DeleteEventAction, Message::TC, ApplicationId);
		deleteDefinition.appendUint8(2);
		deleteDefinition.append<ApplicationProcessId>(1);
		deleteDefinition.append<EventDefinitionId>(2);
		deleteDefinition.append<ApplicationProcessId>(2);
		deleteDefinition.append<EventDefinitionId>(5);
		executeSuccessfully(deleteDefinition);

		REQUIRE(Services.eventAction.eventActionDefinitionMap.count(0) == 1);
		REQUIRE(Services.eventAction.eventActionDefinitionMap.count(2) == 0);
		REQUIRE(Services.eventAction.eventActionDefinitionMap.count(1) == 1);
		REQUIRE(Services.eventAction.eventActionDefinitionMap.count(5) == 0);
	}

	SECTION("Trying to delete an enabled event-action definition") {
		enableEventAction(1);

		Message deleteDefinition(EventActionService::ServiceType, EventActionService::MessageType::DeleteEventAction, Message::TC, ApplicationId);
		deleteDefinition.appendUint8(1);
		deleteDefinition.append<ApplicationProcessId>(0);
		deleteDefinition.append<EventDefinitionId>(1);
		MessageParser::execute(deleteDefinition);

		CHECK(ServiceTests::thrownError(ErrorHandler::EventActionDeleteEnabledDefinitionError));
		CHECK(ServiceTests::countErrors() == 1);
	}

	SECTION("Trying to delete an unknown event-action definition") {
		Message deleteDefinition(EventActionService::ServiceType, EventActionService::MessageType::DeleteEventAction, Message::TC, ApplicationId);
		deleteDefinition.appendUint8(1);
		deleteDefinition.append<ApplicationProcessId>(1);
		deleteDefinition.append<EventDefinitionId>(8);
		MessageParser::execute(deleteDefinition);

		CHECK(ServiceTests::thrownError(ErrorHandler::EventActionUnknownEventActionDefinitionError));
		CHECK(ServiceTests::countErrors() == 1);
	}

	SECTION("Trying to delete an existing event-action definition with the wrong event definition ID") {
		Message deleteDefinition(EventActionService::ServiceType, EventActionService::MessageType::DeleteEventAction, Message::TC, ApplicationId);
		deleteDefinition.appendUint8(2);
		deleteDefinition.append<ApplicationProcessId>(0);
		deleteDefinition.append<EventDefinitionId>(0);
		deleteDefinition.append<ApplicationProcessId>(0);
		deleteDefinition.append<EventDefinitionId>(5);
		MessageParser::execute(deleteDefinition);

		CHECK(ServiceTests::thrownError(ErrorHandler::EventActionUnknownEventActionDefinitionError));
		CHECK(ServiceTests::countErrors() == 2);
	}
}

TEST_CASE("Delete all event-action definitions TC[19,3]", "[service][st19]") {
	initializeEventActionDefinitions();

	REQUIRE(Services.eventAction.eventActionDefinitionMap.size() == 9);

	Message deleteAllDefinitions(EventActionService::ServiceType, EventActionService::MessageType::DeleteAllEventAction, Message::TC, ApplicationId);
	executeSuccessfully(deleteAllDefinitions);

	CHECK(Services.eventAction.eventActionDefinitionMap.empty());
}

TEST_CASE("Disable event-action definitions TC[19,5]", "[service][st19]") {
	initializeEventActionDefinitions();

	SECTION("Simple disable some event-action definitions") {
		Message enableDefinitions(EventActionService::ServiceType, EventActionService::MessageType::EnableEventAction, Message::TC, ApplicationId);
		enableDefinitions.appendUint8(4);
		enableDefinitions.append<ApplicationProcessId>(0);
		enableDefinitions.append<EventDefinitionId>(4);
		enableDefinitions.append<ApplicationProcessId>(1);
		enableDefinitions.append<EventDefinitionId>(2);
		enableDefinitions.append<ApplicationProcessId>(0);
		enableDefinitions.append<EventDefinitionId>(1);
		enableDefinitions.append<ApplicationProcessId>(1);
		enableDefinitions.append<EventDefinitionId>(23);
		executeSuccessfully(enableDefinitions);

		auto range = Services.eventAction.eventActionDefinitionMap.find(4);
		REQUIRE(range->second.enabled);
		REQUIRE(Services.eventAction.eventActionDefinitionMap.find(1)->second.enabled);

		Message disableDefinitions(EventActionService::ServiceType, EventActionService::MessageType::DisableEventAction, Message::TC, ApplicationId);
		disableDefinitions.appendUint8(4);
		disableDefinitions.append<ApplicationProcessId>(0);
		disableDefinitions.append<EventDefinitionId>(4);
		disableDefinitions.append<ApplicationProcessId>(2);
		disableDefinitions.append<EventDefinitionId>(5);
		disableDefinitions.append<ApplicationProcessId>(1);
		disableDefinitions.append<EventDefinitionId>(2);
		disableDefinitions.append<ApplicationProcessId>(0);
		disableDefinitions.append<EventDefinitionId>(1);
		executeSuccessfully(disableDefinitions);

		CHECK(!range->second.enabled);
		CHECK(!Services.eventAction.eventActionDefinitionMap.find(5)->second.enabled);
		CHECK(!Services.eventAction.eventActionDefinitionMap.find(1)->second.enabled);
	}

	SECTION("Trying to disable unknown definitions") {
		Message disableDefinitions(EventActionService::ServiceType, EventActionService::MessageType::DisableEventAction, Message::TC, ApplicationId);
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
		Message disableDefinitions(EventActionService::ServiceType, EventActionService::MessageType::DisableEventAction, Message::TC, ApplicationId);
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
		REQUIRE(!Services.eventAction.eventActionDefinitionMap.empty());

		Message enableAllDefinitions(EventActionService::ServiceType, EventActionService::MessageType::EnableEventAction, Message::TC, ApplicationId);
		enableAllDefinitions.appendUint8(0);
		executeSuccessfully(enableAllDefinitions);
		for (const auto& definition: Services.eventAction.eventActionDefinitionMap) {
			REQUIRE(definition.second.enabled);
		}

		Message disableAllDefinitions(EventActionService::ServiceType, EventActionService::MessageType::DisableEventAction, Message::TC, ApplicationId);
		disableAllDefinitions.appendUint8(0);
		executeSuccessfully(disableAllDefinitions);

		for (const auto& iterator: Services.eventAction.eventActionDefinitionMap) {
			CHECK(!iterator.second.enabled);
		}
	}
}

static Message requestEventActionStatus() {
	Message statusRequest(EventActionService::ServiceType, EventActionService::MessageType::ReportStatusOfEachEventAction, Message::TC, ApplicationId);
	executeSuccessfully(statusRequest);
	REQUIRE(ServiceTests::hasOneMessage());
	const Message Report = ServiceTests::get(0);
	REQUIRE(Report.serviceType == EventActionService::ServiceType);
	REQUIRE(Report.messageType == EventActionService::MessageType::EventActionStatusReport);
	return Report;
}

TEST_CASE("Request event-action definition status TC[19,6]", "[service][st19]") {
	constexpr uint16_t ExpectedDefinitionCount = 0;
	Message report = requestEventActionStatus();
	CHECK(report.readUint16() == ExpectedDefinitionCount);
}

TEST_CASE("Event-action status report TM[19,7]", "[service][st19]") {
	constexpr ApplicationProcessId DefinitionApplicationID = 1;
	constexpr EventDefinitionId EnabledEventDefinitionID = 0;
	constexpr EventDefinitionId DisabledEventDefinitionID = 2;
	constexpr uint8_t DefinitionCount = 2;
	const Message Action(TestService::ServiceType, TestService::MessageType::AreYouAliveTest, Message::TC, ApplicationId);
	Message addDefinitions(EventActionService::ServiceType, EventActionService::MessageType::AddEventAction, Message::TC, ApplicationId);
	addDefinitions.appendUint8(DefinitionCount);
	appendEventAction(addDefinitions, DefinitionApplicationID, EnabledEventDefinitionID, Action);
	appendEventAction(addDefinitions, DefinitionApplicationID, DisabledEventDefinitionID, Action);
	executeSuccessfully(addDefinitions);

	enableEventAction(EnabledEventDefinitionID, DefinitionApplicationID);

	Message report = requestEventActionStatus();
	CHECK(report.readUint16() == DefinitionCount);
	CHECK(report.read<ApplicationProcessId>() == DefinitionApplicationID);
	CHECK(report.read<EventDefinitionId>() == EnabledEventDefinitionID);
	CHECK(report.readBoolean() == DefinitionEnabled);
	CHECK(report.read<ApplicationProcessId>() == DefinitionApplicationID);
	CHECK(report.read<EventDefinitionId>() == DisabledEventDefinitionID);
	CHECK(report.readBoolean() == DefinitionDisabled);
}

static void setEventActionFunction(bool enabled) {
	const auto Type = enabled ? EventActionService::MessageType::EnableEventActionFunction : EventActionService::MessageType::DisableEventActionFunction;
	Message message(EventActionService::ServiceType, Type, Message::TC, ApplicationId);
	executeSuccessfully(message);
	REQUIRE(Services.eventAction.getEventActionFunctionStatus() == enabled);
}

TEST_CASE("Enable event-action function TC[19,8]", "[service][st19]") {
	setEventActionFunction(false);
	setEventActionFunction(true);
}

TEST_CASE("Disable event-action function TC[19,9]", "[service][st19]") {
	REQUIRE(Services.eventAction.getEventActionFunctionStatus());
	setEventActionFunction(false);
}

TEST_CASE("Execute the event action before sending TM[5,3]", "[service][st05][st19]") {
	constexpr EventDefinitionId DefinitionID = EventReportService::AssertionFail;
	const Message Action(TestService::ServiceType, TestService::MessageType::AreYouAliveTest, Message::TC, ApplicationId);
	addEventAction(DefinitionID, Action);
	enableEventAction(DefinitionID);

	Services.eventReport.raiseEvent(DefinitionID, "");
	REQUIRE(ServiceTests::count() == 2);
	CHECK(ServiceTests::get(0).serviceType == TestService::ServiceType);
	CHECK(ServiceTests::get(0).messageType == TestService::MessageType::AreYouAliveTestReport);
	CHECK(ServiceTests::get(1).serviceType == EventReportService::ServiceType);
	CHECK(ServiceTests::get(1).messageType == EventReportService::MessageType::MediumSeverityAnomalyReport);
	CHECK(Services.eventReport.lastMediumSeverityReportTime == ServiceTests::get(1).timeTag);

	Message disableReport(EventReportService::ServiceType,
	                      EventReportService::MessageType::DisableReportGenerationOfEvents, Message::TC, ApplicationId);
	disableReport.appendUint16(SingleDefinition);
	disableReport.append<EventDefinitionId>(DefinitionID);
	executeSuccessfully(disableReport);

	ServiceTests::setMockTime(UTCTimestamp(2024, 4, 10, 10, 15, 0));
	Services.eventReport.raiseEvent(DefinitionID, "");
	CHECK(ServiceTests::count() == 2);
	CHECK(Services.eventReport.mediumSeverityEventCount == 2);
	CHECK(Services.eventReport.mediumSeverityReportCount == 1);
	CHECK(Services.eventReport.lastMediumSeverityReportTime == ServiceTests::get(1).timeTag);
}

TEST_CASE("Execute a TC request", "[service][st19]") {
	ServiceTests::reset();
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

		REQUIRE(Services.eventAction.eventActionDefinitionMap.size() == 3);
		checkEventActionPresent(EventApplicationID, deletingEventDefinitionID, deleteDefinition, DefinitionEnabled);
		checkEventActionPresent(EventApplicationID, followingEventDefinitionID, OtherAction, DefinitionDisabled);
		checkEventActionPresent(EventApplicationID, lastEventDefinitionID, OtherAction, DefinitionEnabled);
		Services.eventAction.executeAction(deletingEventDefinitionID);
		REQUIRE(ServiceTests::hasNoErrors());

		CHECK(ServiceTests::count() == 0);
		CHECK(Services.eventAction.eventActionDefinitionMap.count(followingEventDefinitionID) == 0);
		CHECK(Services.eventAction.eventActionDefinitionMap.size() == 2);
		checkEventActionPresent(EventApplicationID, deletingEventDefinitionID, deleteDefinition, DefinitionEnabled);
		checkEventActionPresent(EventApplicationID, lastEventDefinitionID, OtherAction, DefinitionEnabled);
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

		REQUIRE(Services.eventAction.eventActionDefinitionMap.size() == 2);
		REQUIRE(Services.eventAction.getEventActionFunctionStatus());
		checkEventActionPresent(EventApplicationID, deletingEventDefinitionID, DeleteAllDefinitions, DefinitionEnabled);
		checkEventActionPresent(EventApplicationID, otherEventDefinitionID, OtherAction, DefinitionEnabled);
		Services.eventAction.executeAction(deletingEventDefinitionID);
		REQUIRE(ServiceTests::hasNoErrors());

		CHECK(ServiceTests::count() == 0);
		CHECK(Services.eventAction.eventActionDefinitionMap.empty());
		CHECK(not Services.eventAction.getEventActionFunctionStatus());
	}

	SECTION("Action: Disable event-action definition") {
		constexpr EventDefinitionId DefinitionID = 15;
		Message messageToBeExecuted(EventActionService::ServiceType, EventActionService::MessageType::DisableEventAction, Message::TC, ApplicationId);
		messageToBeExecuted.appendUint8(SingleDefinition);
		messageToBeExecuted.append<ApplicationProcessId>(EventApplicationID);
		messageToBeExecuted.append<EventDefinitionId>(DefinitionID);
		addEventAction(DefinitionID, messageToBeExecuted);
		enableEventAction(DefinitionID);
		setEventActionFunction(false);
		checkEventActionPresent(EventApplicationID, DefinitionID, messageToBeExecuted, DefinitionEnabled);
		Services.eventAction.executeAction(DefinitionID);
		REQUIRE(ServiceTests::hasNoErrors());
		CHECK(ServiceTests::count() == 0);
		checkEventActionPresent(EventApplicationID, DefinitionID, messageToBeExecuted, DefinitionEnabled);

		setEventActionFunction(true);
		Services.eventAction.executeAction(DefinitionID);
		REQUIRE(ServiceTests::hasNoErrors());
		checkEventActionPresent(EventApplicationID, DefinitionID, messageToBeExecuted, DefinitionDisabled);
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
		REQUIRE(not Services.eventAction.eventActionDefinitionMap.contains(AddedEventDefinitionID));
		Services.eventAction.executeAction(AddingEventDefinitionID);
		REQUIRE(ServiceTests::hasNoErrors());
		checkEventActionPresent(EventApplicationID, AddedEventDefinitionID, AddedAction, DefinitionDisabled);

		enableEventAction(AddedEventDefinitionID);
		REQUIRE(ServiceTests::count() == 0);
		Services.eventAction.executeAction(AddedEventDefinitionID);
		REQUIRE(ServiceTests::hasNoErrors());
		REQUIRE(ServiceTests::hasOneMessage());
		const Message Report = ServiceTests::get(0);
		CHECK(Report.serviceType == TestService::ServiceType);
		CHECK(Report.messageType == TestService::MessageType::AreYouAliveTestReport);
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

		Services.eventAction.executeAction(DefinitionID);
		REQUIRE(ServiceTests::hasNoErrors());
		REQUIRE(ServiceTests::hasOneMessage());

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
	Services.eventAction.executeAction(DefinitionID);

	CHECK(ServiceTests::hasNoErrors());
	CHECK(actionFunctionArgument == Argument);
}

TEST_CASE("An invalid stored action is reported without dispatch", "[service][st19]") {
	Services.reset();
	constexpr EventDefinitionId DefinitionID = 1;
	const Message Action(TestService::ServiceType, TestService::MessageType::AreYouAliveTest, Message::TC, ApplicationId);
	addEventAction(DefinitionID, Action);
	enableEventAction(DefinitionID);

	auto& definitions = Services.eventAction.eventActionDefinitionMap;
	const auto definition = definitions.find(DefinitionID);
	REQUIRE(definition != definitions.end());
	REQUIRE(definition->second.enabled);
	auto& request = definition->second.request;

	SECTION("The stored request is a telemetry packet") {
		const Message Telemetry(TestService::ServiceType, TestService::MessageType::AreYouAliveTestReport, Message::TM, ApplicationId);
		const auto Packet = MessageParser::compose(Telemetry);
		REQUIRE(Packet.size() <= request.capacity());
		request.assign(Packet.begin(), Packet.end());
		Services.eventAction.executeAction(DefinitionID);

		CHECK(ServiceTests::thrownError(ErrorHandler::InvalidStoredEventAction));
		CHECK(ServiceTests::countErrors() == SingleError);
		CHECK(ServiceTests::count() == 0);
	}

	if constexpr (ECSSCRCIncluded) {
		SECTION("The stored request has a damaged CRC") {
			constexpr char FlippedBit = 1;
			constexpr uint64_t ErrorCount = 2;
			REQUIRE(not request.empty());
			request.back() ^= FlippedBit;
			Services.eventAction.executeAction(DefinitionID);

			CHECK(ServiceTests::thrownError(ErrorHandler::InvalidCRC));
			CHECK(ServiceTests::thrownError(ErrorHandler::InvalidStoredEventAction));
			CHECK(ServiceTests::countErrors() == ErrorCount);
			CHECK(ServiceTests::count() == 0);
		}
	}
}
