#include <Message.hpp>
#include <ServicePool.hpp>
#include <Services/OnBoardMonitoringService.hpp>
#include <catch2/catch_all.hpp>
#include <etl/array.h>
#include <limits>
#include "ServiceTests.hpp"
#include "etl/functional.h"

OnBoardMonitoringService& onBoardMonitoringService = Services.onBoardMonitoringService;

/**
 * The number of consecutive checks that the tests run to establish a new checking status with the
 * repetition number of the fixtures.
 */
constexpr int TestCheckCount = 6;

/**
 * The time between two consecutive checks in the delta check tests.
 */
constexpr auto CheckInterval = std::chrono::seconds(15);

/**
 * Mock times of consecutive checks, CheckInterval apart.
 */
const etl::array<UTCTimestamp, TestCheckCount> CheckMockTimes = {
	UTCTimestamp(2024, 4, 10, 10, 15, 15),
	UTCTimestamp(2024, 4, 10, 10, 15, 30),
	UTCTimestamp(2024, 4, 10, 10, 15, 45),
	UTCTimestamp(2024, 4, 10, 10, 16, 0),
	UTCTimestamp(2024, 4, 10, 10, 16, 15),
	UTCTimestamp(2024, 4, 10, 10, 16, 30),
};

struct Fixtures {
	PMONExpectedValueCheck monitoringDefinition1 =
	    PMONExpectedValueCheck(8, 5, 10, 8, EventReportService::Event::ParameterOutOfLimits);
	PMONLimitCheck monitoringDefinition2 = PMONLimitCheck(6, 5, 2, 1, 9, 2);
	PMONDeltaCheck monitoringDefinition3 = PMONDeltaCheck(9, 5, 5, 3, 3, 11, 4);
	PMONDeltaCheck monitoringDefinition4 = PMONDeltaCheck(7, 5, 5, 3, 3, 11, 4);

	/*
	 * Constructor to modify monitoring definitions if needed
	 */
	Fixtures() {
		monitoringDefinition1.setMonitoringEnabled(true);
	}
	/**
	 * Singleton function to access the instance	
	 */
	static Fixtures& getInstance() {
		if (not instance.has_value()){
			instance.emplace();
		}
		return *instance;
	}
	/**
	 * Function to reset the singleton
	 */
	static void reset(){
		instance.reset();
	}
	private:
		/**
		* Singleton instance
		*/
		static std::optional<Fixtures> instance;
};

std::optional<Fixtures> Fixtures::instance{};

void initialiseParameterMonitoringDefinitions(OnBoardMonitoringService& service = onBoardMonitoringService) {
	// Reset fixtures to the defaults set up by the constructor
	Fixtures::reset();
	service.addPMONExpectedValueCheck(0, etl::ref(Fixtures::getInstance().monitoringDefinition1));
	service.addPMONLimitCheck(1, etl::ref(Fixtures::getInstance().monitoringDefinition2));
	service.addPMONDeltaCheck(2, etl::ref(Fixtures::getInstance().monitoringDefinition3));
	service.addPMONDeltaCheck(3, etl::ref(Fixtures::getInstance().monitoringDefinition4));
}

TEST_CASE("Enable Parameter Monitoring Definitions") {
	SECTION("3 valid requests to enable Parameter Monitoring Definitions") {
		initialiseParameterMonitoringDefinitions();

		Message request =
		    Message(OnBoardMonitoringService::ServiceType,
		            OnBoardMonitoringService::MessageType::EnableParameterMonitoringDefinitions, Message::TC, 0);
		uint16_t numberOfIds = 3;
		request.appendUint16(numberOfIds);
		etl::array<ParameterId, 3> PMONIds = {0, 1, 2};
		request.append<ParameterId>(PMONIds[0]);
		request.append<ParameterId>(PMONIds[1]);
		request.append<ParameterId>(PMONIds[2]);

		MessageParser::execute(request);
		CHECK(ServiceTests::count() == 0);

		CHECK((onBoardMonitoringService.getPMONDefinition(PMONIds[0]).get().isMonitoringEnabled() == true));
		CHECK((onBoardMonitoringService.getPMONDefinition(PMONIds[1]).get().isMonitoringEnabled() == true));
		CHECK((onBoardMonitoringService.getPMONDefinition(PMONIds[2]).get().isMonitoringEnabled() == true));
		CHECK(onBoardMonitoringService.getPMONDefinition(PMONIds[0]).get().getRepetitionCounter() == 0);
		CHECK(onBoardMonitoringService.getPMONDefinition(PMONIds[1]).get().getRepetitionCounter() == 0);
		CHECK(onBoardMonitoringService.getPMONDefinition(PMONIds[2]).get().getRepetitionCounter() == 0);

		ServiceTests::reset();
		Services.reset();
	}
	SECTION("2 valid requests to enable Parameter Monitoring Definitions and 1 invalid") {
		initialiseParameterMonitoringDefinitions();

		Message request =
		    Message(OnBoardMonitoringService::ServiceType,
		            OnBoardMonitoringService::MessageType::EnableParameterMonitoringDefinitions, Message::TC, 0);
		uint16_t numberOfIds = 4;
		request.appendUint16(numberOfIds);
		etl::array<ParameterId, 4> PMONIds = {0, 10, 1};
		request.append<ParameterId>(PMONIds[0]);
		request.append<ParameterId>(PMONIds[1]);
		request.append<ParameterId>(PMONIds[2]);

		MessageParser::execute(request);
		CHECK(ServiceTests::count() == 1);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::GetNonExistingParameterMonitoringDefinition) == 1);
		CHECK((onBoardMonitoringService.getPMONDefinition(PMONIds[0]).get().isMonitoringEnabled() == true));
		CHECK((onBoardMonitoringService.getPMONDefinition(PMONIds[2]).get().isMonitoringEnabled() == true));
		CHECK(onBoardMonitoringService.getPMONDefinition(PMONIds[0]).get().getRepetitionCounter() == 0);
		CHECK(onBoardMonitoringService.getPMONDefinition(PMONIds[2]).get().getRepetitionCounter() == 0);

		ServiceTests::reset();
		Services.reset();
	}
	SECTION("Enabling resets the repetition counter and keeps the repetition number") {
		initialiseParameterMonitoringDefinitions();
		constexpr uint16_t numberOfIds = 1;
		constexpr ParameterId PMONId = 1;
		constexpr PMONRepetitionNumber repetitionCounter = 3;
		constexpr PMONRepetitionNumber resetRepetitionCounter = 0;
		auto& definition = onBoardMonitoringService.getPMONDefinition(PMONId).get();
		const PMONRepetitionNumber repetitionNumber = definition.getRepetitionNumber();
		definition.setRepetitionCounter(repetitionCounter);

		Message request(OnBoardMonitoringService::ServiceType,
		                OnBoardMonitoringService::MessageType::EnableParameterMonitoringDefinitions, Message::TC, ApplicationId);
		request.appendUint16(numberOfIds);
		request.append<ParameterId>(PMONId);

		MessageParser::execute(request);

		CHECK(ServiceTests::hasNoErrors());
		CHECK(definition.getRepetitionCounter() == resetRepetitionCounter);
		CHECK(definition.getRepetitionNumber() == repetitionNumber);

		ServiceTests::reset();
		Services.reset();
	}
}

TEST_CASE("Disable Parameter Monitoring Definitions") {
	SECTION("3 valid requests to disable Parameter Monitoring Definitions") {
		initialiseParameterMonitoringDefinitions();
		Message request =
		    Message(OnBoardMonitoringService::ServiceType,
		            OnBoardMonitoringService::MessageType::DisableParameterMonitoringDefinitions, Message::TC, 0);
		uint16_t numberOfIds = 3;
		request.appendUint16(numberOfIds);
		etl::array<ParameterId, 3> PMONIds = {0, 1, 2};
		request.append<ParameterId>(PMONIds[0]);
		request.append<ParameterId>(PMONIds[1]);
		request.append<ParameterId>(PMONIds[2]);
		onBoardMonitoringService.getPMONDefinition(PMONIds[0]).get().setMonitoringEnabled(true);
		onBoardMonitoringService.getPMONDefinition(PMONIds[1]).get().setMonitoringEnabled(true);
		onBoardMonitoringService.getPMONDefinition(PMONIds[2]).get().setMonitoringEnabled(true);

		MessageParser::execute(request);
		CHECK(ServiceTests::count() == 0);
		CHECK(onBoardMonitoringService.getPMONDefinition(PMONIds[0]).get().isMonitoringEnabled() == false);
		CHECK(onBoardMonitoringService.getPMONDefinition(PMONIds[1]).get().isMonitoringEnabled() == false);
		CHECK(onBoardMonitoringService.getPMONDefinition(PMONIds[2]).get().isMonitoringEnabled() == false);
		CHECK(onBoardMonitoringService.getPMONDefinition(PMONIds[0]).get().getCheckingStatus() == PMON::Unchecked);
		CHECK(onBoardMonitoringService.getPMONDefinition(PMONIds[1]).get().getCheckingStatus() == PMON::Unchecked);
		CHECK(onBoardMonitoringService.getPMONDefinition(PMONIds[2]).get().getCheckingStatus() == PMON::Unchecked);

		ServiceTests::reset();
		Services.reset();
	}
	SECTION("3 valid requests to disable Parameter Monitoring Definitions and 1 invalid") {
		initialiseParameterMonitoringDefinitions();
		Message request =
		    Message(OnBoardMonitoringService::ServiceType,
		            OnBoardMonitoringService::MessageType::DisableParameterMonitoringDefinitions, Message::TC, 0);
		uint16_t numberOfIds = 4;
		request.appendUint16(numberOfIds);
		etl::array<ParameterId, 4> PMONIds = {0, 10, 1, 2};
		request.append<ParameterId>(PMONIds[0]);
		request.append<ParameterId>(PMONIds[1]);
		request.append<ParameterId>(PMONIds[2]);
		request.append<ParameterId>(PMONIds[3]);
		onBoardMonitoringService.getPMONDefinition(PMONIds[0]).get().setMonitoringEnabled(true);
		onBoardMonitoringService.getPMONDefinition(PMONIds[2]).get().setMonitoringEnabled(true);
		onBoardMonitoringService.getPMONDefinition(PMONIds[3]).get().setMonitoringEnabled(true);
		MessageParser::execute(request);
		CHECK(ServiceTests::count() == 1);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::GetNonExistingParameterMonitoringDefinition) == 1);
		CHECK(onBoardMonitoringService.getPMONDefinition(PMONIds[0]).get().isMonitoringEnabled() == false);
		CHECK(onBoardMonitoringService.getPMONDefinition(PMONIds[2]).get().isMonitoringEnabled() == false);
		CHECK(onBoardMonitoringService.getPMONDefinition(PMONIds[3]).get().isMonitoringEnabled() == false);
		CHECK(onBoardMonitoringService.getPMONDefinition(PMONIds[0]).get().getCheckingStatus() == PMON::Unchecked);
		CHECK(onBoardMonitoringService.getPMONDefinition(PMONIds[2]).get().getCheckingStatus() == PMON::Unchecked);
		CHECK(onBoardMonitoringService.getPMONDefinition(PMONIds[3]).get().getCheckingStatus() == PMON::Unchecked);

		ServiceTests::reset();
		Services.reset();
	}
}

TEST_CASE("Change Maximum Transition Reporting Delay") {
	initialiseParameterMonitoringDefinitions();
	Message request =
	    Message(OnBoardMonitoringService::ServiceType,
	            OnBoardMonitoringService::MessageType::ChangeMaximumTransitionReportingDelay, Message::TC, 0);
	uint16_t newMaximumTransitionReportingDelay = 10;
	request.appendUint16(newMaximumTransitionReportingDelay);
	MessageParser::execute(request);
	CHECK(ServiceTests::count() == 0);
	CHECK(onBoardMonitoringService.maximumTransitionReportingDelay == newMaximumTransitionReportingDelay);

	ServiceTests::reset();
	Services.reset();
}

TEST_CASE("Delete all Parameter Monitoring Definitions") {
	SECTION("Valid request to delete all Parameter Monitoring Definitions") {
		OnBoardMonitoringService oBMService = OnBoardMonitoringService(false);
		initialiseParameterMonitoringDefinitions(oBMService);
		Message request =
		    Message(OnBoardMonitoringService::ServiceType,
		            OnBoardMonitoringService::MessageType::DeleteAllParameterMonitoringDefinitions, Message::TC, 0);
		oBMService.deleteAllParameterMonitoringDefinitions(request);
		CHECK(ServiceTests::count() == 0);
		CHECK(oBMService.isPMONListEmpty());

		ServiceTests::reset();
		Services.reset();
	}
	SECTION("Invalid request to delete all Parameter Monitoring Definitions") {
		OnBoardMonitoringService oBMService = OnBoardMonitoringService(true);
		initialiseParameterMonitoringDefinitions(oBMService);
		Message request =
		    Message(OnBoardMonitoringService::ServiceType,
		            OnBoardMonitoringService::MessageType::DeleteAllParameterMonitoringDefinitions, Message::TC, 0);
		oBMService.deleteAllParameterMonitoringDefinitions(request);
		CHECK(ServiceTests::count() == 1);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::InvalidRequestToDeleteAllParameterMonitoringDefinitions) ==
		      1);

		CHECK(!oBMService.isPMONListEmpty());

		ServiceTests::reset();
		Services.reset();
	}
}

TEST_CASE("Add Parameter Monitoring Definitions") {
	SECTION("Valid Request to add Parameter Monitoring Definitions") {
		Message request =
		    Message(OnBoardMonitoringService::ServiceType,
		            OnBoardMonitoringService::MessageType::AddParameterMonitoringDefinitions, Message::TC, 0);
		uint16_t numberOfIds = 1;
		request.appendUint16(numberOfIds);
		ParameterId PMONId = 0;
		ParameterId monitoredParameterId = 0;
		PMONRepetitionNumber repetitionNumber = 5;
		PMONLimit lowLimit = 3;
		EventDefinitionId belowLowLimitEvent = 8;
		PMONLimit highLimit = 8;
		EventDefinitionId aboveHighLimitEvent = 10;

		request.appendEnum16(PMONId);
		request.append<ParameterId>(monitoredParameterId);
		request.append<PMONRepetitionNumber>(repetitionNumber);
		request.append<PMON::CheckType>(PMON::CheckType::Limit);
		request.append<PMONLimit>(lowLimit);
		request.append<EventDefinitionId>(belowLowLimitEvent);
		request.append<PMONLimit>(highLimit);
		request.append<EventDefinitionId>(aboveHighLimitEvent);

		MessageParser::execute(request);
		CHECK(ServiceTests::count() == 0);
		CHECK(onBoardMonitoringService.getCount(PMONId) == 1);

		auto definition = onBoardMonitoringService.getPMONDefinition(PMONId);
		auto& pmon = definition.get();

		CHECK(pmon.getRepetitionNumber() == repetitionNumber);
		CHECK(pmon.isMonitoringEnabled() == false);
		CHECK(pmon.getCheckingStatus() == PMON::Unchecked);

		auto& limitCheck = static_cast<PMONLimitCheck&>(pmon);
		CHECK(limitCheck.getLowLimit() == lowLimit);
		CHECK(limitCheck.getBelowLowLimitEvent() == belowLowLimitEvent);
		CHECK(limitCheck.getHighLimit() == highLimit);
		CHECK(limitCheck.getAboveHighLimitEvent() == aboveHighLimitEvent);

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("Parameter Monitoring List is full") {
		initialiseParameterMonitoringDefinitions();
		uint16_t numberOfIds = 1;
		ParameterId monitoredParameterId = 5;
		PMONRepetitionNumber repetitionNumber = 5;
		Message request =
		    Message(OnBoardMonitoringService::ServiceType,
		            OnBoardMonitoringService::MessageType::AddParameterMonitoringDefinitions, Message::TC, 0);
		request.appendUint16(numberOfIds);
		request.append<ParameterId>(monitoredParameterId);
		request.append<PMONRepetitionNumber>(repetitionNumber);
		request.append<PMON::CheckType>(PMON::CheckType::ExpectedValue);

		MessageParser::execute(request);
		CHECK(ServiceTests::count() == 1);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::ParameterMonitoringListIsFull) == 1);
		ServiceTests::reset();
		Services.reset();
	}

	SECTION("Parameter Monitoring Definition already exists") {
		initialiseParameterMonitoringDefinitions();
		uint16_t numberOfIds = 1;
		ParameterId monitoredParameterId = 0;
		PMONRepetitionNumber repetitionNumber = 0;

		Message request =
		    Message(OnBoardMonitoringService::ServiceType,
		            OnBoardMonitoringService::MessageType::AddParameterMonitoringDefinitions, Message::TC, 0);
		request.appendUint16(numberOfIds);
		request.append<ParameterId>(monitoredParameterId);
		request.append<PMONRepetitionNumber>(repetitionNumber);
		request.append<PMON::CheckType>(PMON::CheckType::ExpectedValue);

		MessageParser::execute(request);
		CHECK(ServiceTests::count() == 1);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::AddAlreadyExistingParameter) == 1);
		ServiceTests::reset();
		Services.reset();
	}

	SECTION("Add Parameter Monitoring Definition with a non-existing parameter") {
		uint16_t numberOfIds = 1;
		PMONRepetitionNumber repetitionNumber = 5;

		Message request =
		    Message(OnBoardMonitoringService::ServiceType,
		            OnBoardMonitoringService::MessageType::AddParameterMonitoringDefinitions, Message::TC, 0);
		request.appendUint16(numberOfIds);
		request.append<PMONRepetitionNumber>(repetitionNumber);
		request.append<PMON::CheckType>(PMON::CheckType::ExpectedValue);

		MessageParser::execute(request);
		CHECK(ServiceTests::count() == 1);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::GetNonExistingParameterMonitoringDefinition) == 1);
		ServiceTests::reset();
		Services.reset();
	}

	SECTION("High limit is lower than low limit") {
		uint16_t numberOfIds = 1;
		ParameterId PMONId = 0;
		ParameterId monitoredParameterId = 0;
		PMONRepetitionNumber repetitionNumber = 5;
		PMONLimit lowLimit = 6;
		PMONLimit highLimit = 2;
		EventDefinitionId belowLowLimitEventId = 1;
		EventDefinitionId aboveHighLimitEventId = 2;

		Message request =
		    Message(OnBoardMonitoringService::ServiceType,
		            OnBoardMonitoringService::MessageType::AddParameterMonitoringDefinitions, Message::TC, 0);
		request.appendUint16(numberOfIds);
		request.append<ParameterId>(PMONId);
		request.append<ParameterId>(monitoredParameterId);
		request.append<PMONRepetitionNumber>(repetitionNumber);
		request.append<PMON::CheckType>(PMON::CheckType::Limit);
		request.append<PMONLimit>(lowLimit);
		request.append<EventDefinitionId>(belowLowLimitEventId);
		request.append<PMONLimit>(highLimit);
		request.append<EventDefinitionId>(aboveHighLimitEventId);

		MessageParser::execute(request);
		CHECK(ServiceTests::count() == 1);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::HighLimitIsLowerThanLowLimit) == 1);
		ServiceTests::reset();
		Services.reset();
	}

	SECTION("High threshold is lower than low threshold") {
		uint16_t numberOfIds = 1;
		ParameterId PMONId = 0;
		ParameterId monitoredParameterId = 0;
		PMONRepetitionNumber repetitionNumber = 5;
		DeltaThreshold lowDeltaThreshold = 8;
		DeltaThreshold highDeltaThreshold = 2;
		EventDefinitionId belowLowThresholdEventId = 1;
		EventDefinitionId aboveHighThresholdEventId = 2;
		NumberOfConsecutiveDeltaChecks numberOfConsecutiveDeltaChecks = 5;

		Message request =
		    Message(OnBoardMonitoringService::ServiceType,
		            OnBoardMonitoringService::MessageType::AddParameterMonitoringDefinitions, Message::TC, 0);
		request.appendUint16(numberOfIds);
		request.append<ParameterId>(PMONId);
		request.appendUint16(monitoredParameterId);
		request.appendUint16(repetitionNumber);
		request.append<PMON::CheckType>(PMON::CheckType::Delta);
		request.append<DeltaThreshold>(lowDeltaThreshold);
		request.append<EventDefinitionId>(belowLowThresholdEventId);
		request.append<DeltaThreshold>(highDeltaThreshold);
		request.append<EventDefinitionId>(aboveHighThresholdEventId);
		request.append<NumberOfConsecutiveDeltaChecks>(numberOfConsecutiveDeltaChecks);

		MessageParser::execute(request);
		CHECK(ServiceTests::count() == 1);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::HighThresholdIsLowerThanLowThreshold) == 1);

		ServiceTests::reset();
		Services.reset();
	}
}

TEST_CASE("Delete Parameter Monitoring Definitions") {
	SECTION("Valid request to Delete Parameter Monitoring Definitions") {
		initialiseParameterMonitoringDefinitions();
		const uint16_t numberOfIds = 2;
		etl::array<uint16_t, numberOfIds> PMONIds = {2, 3};

		Message request =
		    Message(OnBoardMonitoringService::ServiceType,
		            OnBoardMonitoringService::MessageType::DeleteParameterMonitoringDefinitions, Message::TC, 0);
		request.appendUint16(numberOfIds);
		request.appendEnum16(PMONIds[0]);
		request.appendEnum16(PMONIds[1]);

		MessageParser::execute(request);

		CHECK(onBoardMonitoringService.getCount(PMONIds[0]) == 0);
		CHECK(onBoardMonitoringService.getCount(PMONIds[1]) == 0);

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("Invalid request to Delete Parameter Monitoring Definitions") {
		initialiseParameterMonitoringDefinitions();
		const uint16_t numberOfIds = 1;
		uint16_t PMONId = 0;

		Message request =
		    Message(OnBoardMonitoringService::ServiceType,
		            OnBoardMonitoringService::MessageType::DeleteParameterMonitoringDefinitions, Message::TC, 0);

		request.appendUint16(numberOfIds);
		request.appendEnum16(PMONId);

		MessageParser::execute(request);

		CHECK(onBoardMonitoringService.getCount(PMONId) == 1);

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("One valid and one invalid request to Delete Parameter Monitoring Definitions") {
		initialiseParameterMonitoringDefinitions();
		const uint16_t numberOfIds = 2;
		etl::array<uint16_t, numberOfIds> PMONIds = {0, 1};

		Message request =
		    Message(OnBoardMonitoringService::ServiceType,
		            OnBoardMonitoringService::MessageType::DeleteParameterMonitoringDefinitions, Message::TC, 0);

		request.appendUint16(numberOfIds);
		request.appendEnum16(PMONIds[0]);
		request.appendEnum16(PMONIds[1]);

		MessageParser::execute(request);

		CHECK(ServiceTests::count() == 1);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::InvalidRequestToDeleteParameterMonitoringDefinition) == 1);

		CHECK(onBoardMonitoringService.getCount(PMONIds[0]) == 1);
		CHECK(onBoardMonitoringService.getCount(PMONIds[1]) == 0);

		ServiceTests::reset();
		Services.reset();
	}
}

TEST_CASE("Modify Parameter Monitoring Definitions") {
	SECTION("Valid Request to Modify Parameter Monitoring Definitions") {
		initialiseParameterMonitoringDefinitions();
		uint16_t numberOfIds = 1;
		ParameterId PMONId = 1;
		ParameterId monitoredParameterId = 6;
		PMONRepetitionNumber repetitionNumber = 5;
		PMONLimit lowLimit = 4;
		PMONLimit highLimit = 10;
		EventDefinitionId belowLowLimitEvent = 9;
		EventDefinitionId aboveHighLimitEvent = 11;

		Message request = Message(OnBoardMonitoringService::ServiceType,
		                          OnBoardMonitoringService::MessageType::ModifyParameterMonitoringDefinitions, Message::TC, 0);
		request.appendUint16(numberOfIds);
		request.append<ParameterId>(PMONId);
		request.append<ParameterId>(monitoredParameterId);
		request.append<PMONRepetitionNumber>(repetitionNumber);
		request.append<PMON::CheckType>(PMON::CheckType::Limit);
		request.append<PMONLimit>(lowLimit);
		request.append<EventDefinitionId>(belowLowLimitEvent);
		request.append<PMONLimit>(highLimit);
		request.append<EventDefinitionId>(aboveHighLimitEvent);

		MessageParser::execute(request);
		CHECK(ServiceTests::count() == 0);

		CHECK(onBoardMonitoringService.getCount(PMONId) == 1);

		auto& baseDefinition = onBoardMonitoringService.getPMONDefinition(PMONId).get();
		auto& modifiedDefinition = static_cast<PMONLimitCheck&>(baseDefinition);

		CHECK(modifiedDefinition.getRepetitionNumber() == repetitionNumber);
		CHECK(modifiedDefinition.getLowLimit() == lowLimit);
		CHECK(modifiedDefinition.getHighLimit() == highLimit);
		CHECK(modifiedDefinition.getBelowLowLimitEvent() == belowLowLimitEvent);
		CHECK(modifiedDefinition.getAboveHighLimitEvent() == aboveHighLimitEvent);

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("Modify Parameter Not In The Parameter Monitoring List") {
		initialiseParameterMonitoringDefinitions();
		uint16_t numberOfIds = 1;
		ParameterId PMONIdNotInList = 100;
		ParameterId monitoredParameterId = 7;
		PMONRepetitionNumber repetitionNumber = 5;
		PMONLimit lowLimit = 4;
		PMONLimit highLimit = 10;
		EventDefinitionId belowLowLimitEvent = 9;
		EventDefinitionId aboveHighLimitEvent = 11;

		Message request = Message(OnBoardMonitoringService::ServiceType,
		                          OnBoardMonitoringService::MessageType::ModifyParameterMonitoringDefinitions, Message::TC, 0);
		request.appendUint16(numberOfIds);
		request.append<ParameterId>(PMONIdNotInList);
		request.append<ParameterId>(monitoredParameterId);
		request.append<PMONRepetitionNumber>(repetitionNumber);
		request.append<PMON::CheckType>(PMON::CheckType::Limit);
		request.append<PMONLimit>(lowLimit);
		request.append<EventDefinitionId>(belowLowLimitEvent);
		request.append<PMONLimit>(highLimit);
		request.append<EventDefinitionId>(aboveHighLimitEvent);

		MessageParser::execute(request);

		CHECK(ServiceTests::count() == 1);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::ModifyParameterNotInTheParameterMonitoringList) == 1);
		ServiceTests::reset();
		Services.reset();
	}

	SECTION("Different Parameter Monitoring Definition And Monitored Parameter") {
		initialiseParameterMonitoringDefinitions();
		uint16_t numberOfIds = 1;
		ParameterId existingPMONId = 1;
		ParameterId wrongMonitoredParameterId = 999;
		PMONRepetitionNumber repetitionNumber = 5;
		PMONLimit lowLimit = 4;
		PMONLimit highLimit = 10;
		EventDefinitionId belowLowLimitEvent = 9;
		EventDefinitionId aboveHighLimitEvent = 11;

		Message request = Message(OnBoardMonitoringService::ServiceType,
		                          OnBoardMonitoringService::MessageType::ModifyParameterMonitoringDefinitions, Message::TC, 0);
		request.appendUint16(numberOfIds);
		request.append<ParameterId>(existingPMONId);
		request.append<ParameterId>(wrongMonitoredParameterId);
		request.append<PMONRepetitionNumber>(repetitionNumber);
		request.append<PMON::CheckType>(PMON::CheckType::Limit);
		request.append<PMONLimit>(lowLimit);
		request.append<EventDefinitionId>(belowLowLimitEvent);
		request.append<PMONLimit>(highLimit);
		request.append<EventDefinitionId>(aboveHighLimitEvent);

		MessageParser::execute(request);

		CHECK(ServiceTests::count() == 1);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::DifferentParameterMonitoringDefinitionAndMonitoredParameter) == 1);
		ServiceTests::reset();
		Services.reset();
	}

	SECTION("High Limit Is Lower Than Low Limit") {
		initialiseParameterMonitoringDefinitions();
		uint16_t numberOfIds = 1;
		ParameterId PMONId = 1;
		ParameterId monitoredParameterId = 6;
		PMONRepetitionNumber repetitionNumber = 5;
		PMONLimit lowLimit = 10;
		PMONLimit highLimit = 4;
		EventDefinitionId belowLowLimitEvent = 9;
		EventDefinitionId aboveHighLimitEvent = 11;

		Message request = Message(OnBoardMonitoringService::ServiceType,
		                          OnBoardMonitoringService::MessageType::ModifyParameterMonitoringDefinitions, Message::TC, 0);
		request.appendUint16(numberOfIds);
		request.append<ParameterId>(PMONId);
		request.append<ParameterId>(monitoredParameterId);
		request.append<PMONRepetitionNumber>(repetitionNumber);
		request.append<PMON::CheckType> (PMON::CheckType::Limit);
		request.append<PMONLimit>(lowLimit);
		request.append<EventDefinitionId>(belowLowLimitEvent);
		request.append<PMONLimit>(highLimit);
		request.append<EventDefinitionId>(aboveHighLimitEvent);

		MessageParser::execute(request);

		CHECK(ServiceTests::count() == 1);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::HighLimitIsLowerThanLowLimit) == 1);
		ServiceTests::reset();
		Services.reset();
	}

	SECTION("High Threshold Is Lower Than Low Threshold") {
		initialiseParameterMonitoringDefinitions();
		uint16_t numberOfIds = 1;
		ParameterId PMONId = 1;
		ParameterId monitoredParameterId = 6;
		PMONRepetitionNumber repetitionNumber = 5;
		DeltaThreshold lowDeltaThreshold = 8;
		DeltaThreshold highDeltaThreshold = 2;
		EventDefinitionId belowLowThresholdEventId = 1;
		EventDefinitionId aboveHighThresholdEventId = 2;
		NumberOfConsecutiveDeltaChecks numberOfConsecutiveDeltaChecks = 5;

		Message request =
		    Message(OnBoardMonitoringService::ServiceType,
		            OnBoardMonitoringService::MessageType::ModifyParameterMonitoringDefinitions, Message::TC, 0);
		request.appendUint16(numberOfIds);
		request.append<ParameterId>(PMONId);
		request.appendUint16(monitoredParameterId);
		request.appendUint16(repetitionNumber);
		request.append<PMON::CheckType>(PMON::CheckType::Delta);
		request.append<DeltaThreshold>(lowDeltaThreshold);
		request.append<EventDefinitionId>(belowLowThresholdEventId);
		request.append<DeltaThreshold>(highDeltaThreshold);
		request.append<EventDefinitionId>(aboveHighThresholdEventId);
		request.append<NumberOfConsecutiveDeltaChecks>(numberOfConsecutiveDeltaChecks);

		MessageParser::execute(request);
		CHECK(ServiceTests::count() == 1);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::HighThresholdIsLowerThanLowThreshold) == 1);

		ServiceTests::reset();
		Services.reset();
	}
}

TEST_CASE("Report Parameter Monitoring Definitions") {
	SECTION("Valid request to report Parameter Monitoring Definitions") {
		initialiseParameterMonitoringDefinitions();
		uint16_t numberOfIds = 4;
		Message request =
		    Message(OnBoardMonitoringService::ServiceType,
		            OnBoardMonitoringService::MessageType::ReportParameterMonitoringDefinitions, Message::TC, 0);
		request.appendUint16(numberOfIds);
		etl::array<uint16_t, 4> PMONIds = {0, 1, 2, 3};
		request.appendEnum16(PMONIds[0]);
		request.appendEnum16(PMONIds[1]);
		request.appendEnum16(PMONIds[2]);
		request.appendEnum16(PMONIds[3]);
		MessageParser::execute(request);
		CHECK(ServiceTests::count() == 1);

		Message report = ServiceTests::get(0);
		CHECK(report.serviceType == OnBoardMonitoringService::ServiceType);
		CHECK(report.messageType == OnBoardMonitoringService::MessageType::ParameterMonitoringDefinitionReport);
		CHECK(report.readUint16() == onBoardMonitoringService.maximumTransitionReportingDelay);
		CHECK(report.readUint16() == numberOfIds);

		auto& pmon0 = onBoardMonitoringService.getPMONDefinition(PMONIds[0]).get();

		CHECK(report.readEnum16() == PMONIds[0]);
		CHECK(report.read<ParameterId>() == onBoardMonitoringService.getPMONDefinition(PMONIds[0]).get().getMonitoredParameterId());
		CHECK(report.readEnum8() == onBoardMonitoringService.getPMONDefinition(PMONIds[0]).get().isMonitoringEnabled());
		CHECK(report.read<PMONRepetitionNumber>() == onBoardMonitoringService.getPMONDefinition(PMONIds[0]).get().getRepetitionNumber());

		REQUIRE(pmon0.getCheckType() == PMON::CheckType::ExpectedValue);
		auto expectedValueCheck = static_cast<PMONExpectedValueCheck&>(pmon0);
		CHECK(report.read<PMON::CheckType>() == (PMON::CheckType::ExpectedValue));
		CHECK(report.read<PMONBitMask>() == expectedValueCheck.getMask());
		CHECK(report.read<PMONExpectedValue>() == expectedValueCheck.getExpectedValue());
		CHECK(report.read<EventDefinitionId>() == expectedValueCheck.getUnexpectedValueEvent());

		auto& pmon1 = onBoardMonitoringService.getPMONDefinition(PMONIds[1]).get();

		CHECK(report.readEnum16() == PMONIds[1]);
		CHECK(report.read<ParameterId>() == onBoardMonitoringService.getPMONDefinition(PMONIds[1]).get().getMonitoredParameterId());
		CHECK(report.readEnum8() == onBoardMonitoringService.getPMONDefinition(PMONIds[1]).get().isMonitoringEnabled());
		CHECK(report.read<PMONRepetitionNumber>() == onBoardMonitoringService.getPMONDefinition(PMONIds[1]).get().getRepetitionNumber());

		REQUIRE(pmon1.getCheckType() == PMON::CheckType::Limit);
		auto limitCheck = static_cast<PMONLimitCheck&>(pmon1);
		CHECK(report.read<PMON::CheckType>() == (PMON::CheckType::Limit));
		CHECK(report.read<PMONLimit>() == limitCheck.getLowLimit());
		CHECK(report.read<EventDefinitionId>() == limitCheck.getBelowLowLimitEvent());
		CHECK(report.read<PMONLimit>() == limitCheck.getHighLimit());
		CHECK(report.read<EventDefinitionId>() == limitCheck.getAboveHighLimitEvent());

		auto& pmon2 = onBoardMonitoringService.getPMONDefinition(PMONIds[2]).get();
		CHECK(report.readEnum16() == PMONIds[2]);
		CHECK(report.read<ParameterId>() == onBoardMonitoringService.getPMONDefinition(PMONIds[2]).get().getMonitoredParameterId());
		CHECK(report.readEnum8() == onBoardMonitoringService.getPMONDefinition(PMONIds[2]).get().isMonitoringEnabled());
		CHECK(report.read<PMONRepetitionNumber>() == onBoardMonitoringService.getPMONDefinition(PMONIds[2]).get().getRepetitionNumber());

		REQUIRE(pmon2.getCheckType() == PMON::CheckType::Delta);
		auto deltaCheck = static_cast<PMONDeltaCheck&>(pmon2);
		CHECK(report.read<PMON::CheckType>() == (PMON::CheckType::Delta));
		CHECK(report.read<DeltaThreshold>() == deltaCheck.getLowDeltaThreshold());
		CHECK(report.read<EventDefinitionId>() == deltaCheck.getBelowLowThresholdEvent());
		CHECK(report.read<DeltaThreshold>() == deltaCheck.getHighDeltaThreshold());
		CHECK(report.read<EventDefinitionId>() == deltaCheck.getAboveHighThresholdEvent());
		CHECK(report.read<NumberOfConsecutiveDeltaChecks>() == deltaCheck.getNumberOfConsecutiveDeltaChecks());

		auto& pmon3 = onBoardMonitoringService.getPMONDefinition(PMONIds[3]).get();
		CHECK(report.readEnum16() == PMONIds[3]);
		CHECK(report.read<ParameterId>() == onBoardMonitoringService.getPMONDefinition(PMONIds[3]).get().getMonitoredParameterId());
		CHECK(report.readEnum8() == onBoardMonitoringService.getPMONDefinition(PMONIds[3]).get().isMonitoringEnabled());
		CHECK(report.read<PMONRepetitionNumber>() == onBoardMonitoringService.getPMONDefinition(PMONIds[3]).get().getRepetitionNumber());

		REQUIRE(pmon3.getCheckType() == PMON::CheckType::Delta);
		auto deltaCheck1 = static_cast<PMONDeltaCheck&>(pmon3);
		CHECK(report.read<PMON::CheckType>() == (PMON::CheckType::Delta));
		CHECK(report.read<DeltaThreshold>() == deltaCheck1.getLowDeltaThreshold());
		CHECK(report.read<EventDefinitionId>() == deltaCheck1.getBelowLowThresholdEvent());
		CHECK(report.read<DeltaThreshold>() == deltaCheck1.getHighDeltaThreshold());
		CHECK(report.read<EventDefinitionId>() == deltaCheck1.getAboveHighThresholdEvent());
		CHECK(report.read<NumberOfConsecutiveDeltaChecks>() == deltaCheck1.getNumberOfConsecutiveDeltaChecks());

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("Invalid request to report Parameter Monitoring Definitions") {
		initialiseParameterMonitoringDefinitions();
		uint16_t numberOfIds = 1;
		uint16_t PMONId = 5;
		Message request =
		    Message(OnBoardMonitoringService::ServiceType,
		            OnBoardMonitoringService::MessageType::ReportParameterMonitoringDefinitions, Message::TC, 0);
		request.appendUint16(numberOfIds);
		request.appendEnum16(PMONId);
		MessageParser::execute(request);
		CHECK(ServiceTests::count() == 2);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::ReportParameterNotInTheParameterMonitoringList) == 1);
		ServiceTests::reset();
		Services.reset();
	}

	SECTION("One invalid and one valid request to report Parameter Monitoring Definitions") {
		initialiseParameterMonitoringDefinitions();
		uint16_t numberOfIds = 2;
		constexpr uint16_t numberOfReportedDefinitions = 1;
		Message request =
		    Message(OnBoardMonitoringService::ServiceType,
		            OnBoardMonitoringService::MessageType::ReportParameterMonitoringDefinitions, Message::TC, 0);
		request.appendUint16(numberOfIds);
		etl::array<uint16_t, 2> PMONIds = {0, 5};
		request.appendEnum16(PMONIds[0]);
		request.appendEnum16(PMONIds[1]);
		MessageParser::execute(request);
		CHECK(ServiceTests::count() == 2);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::ReportParameterNotInTheParameterMonitoringList) == 1);

		Message report = ServiceTests::get(1);

		CHECK(report.serviceType == OnBoardMonitoringService::ServiceType);
		CHECK(report.messageType == OnBoardMonitoringService::MessageType::ParameterMonitoringDefinitionReport);
		CHECK(report.readUint16() == onBoardMonitoringService.maximumTransitionReportingDelay);
		CHECK(report.readUint16() == numberOfReportedDefinitions);

		auto definitionOpt0 = onBoardMonitoringService.getPMONDefinition(PMONIds[0]);
		auto& pmon0 = definitionOpt0.get();

		CHECK(report.readEnum16() == PMONIds[0]);
		CHECK(report.read<ParameterId>() == onBoardMonitoringService.getPMONDefinition(PMONIds[0]).get().getMonitoredParameterId());
		CHECK(report.readEnum8() == onBoardMonitoringService.getPMONDefinition(PMONIds[0]).get().isMonitoringEnabled());
		CHECK(report.read<PMONRepetitionNumber>() == onBoardMonitoringService.getPMONDefinition(PMONIds[0]).get().getRepetitionNumber());

		REQUIRE(pmon0.getCheckType() == PMON::CheckType::ExpectedValue);
		auto expectedValueCheck = static_cast<PMONExpectedValueCheck&>(pmon0);
		CHECK(report.read<PMON::CheckType>() == (PMON::CheckType::ExpectedValue));
		CHECK(report.read<PMONBitMask>() == expectedValueCheck.getMask());
		CHECK(report.read<PMONExpectedValue>() == expectedValueCheck.getExpectedValue());
		CHECK(report.read<EventDefinitionId>() == expectedValueCheck.getUnexpectedValueEvent());
		CHECK(report.readPosition == report.dataSize);

		ServiceTests::reset();
		Services.reset();
	}
}

TEST_CASE("Limit Check Behavior") {
	SECTION("Value within limits") {
		initialiseParameterMonitoringDefinitions();
		auto& pmon = Fixtures::getInstance().monitoringDefinition2;
		auto& param = dynamic_cast<Parameter<uint32_t>&>(pmon.monitoredParameter.get());

		param.setValue(5);
		for (int i = 0; i < TestCheckCount; i++) {
			pmon.performCheck();
		}
		CHECK(pmon.getCheckingStatus() == PMON::WithinLimits);
		CHECK(pmon.getRepetitionCounter() == TestCheckCount);

		pmon.performCheck();
		CHECK(pmon.getRepetitionCounter() == TestCheckCount + 1);

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("Value below low limit") {
		initialiseParameterMonitoringDefinitions();
		auto& pmon = Fixtures::getInstance().monitoringDefinition2;
		auto& param = dynamic_cast<Parameter<uint32_t>&>(pmon.monitoredParameter.get());

		param.setValue(1);
		REQUIRE(param.getValue() == 1);

		for (int i = 0; i < TestCheckCount; i++) {
			pmon.performCheck();
		}
		CHECK(pmon.getCheckingStatus() == PMON::BelowLowLimit);
		CHECK(pmon.getRepetitionCounter() == TestCheckCount);

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("Value above high limit") {
		initialiseParameterMonitoringDefinitions();
		auto& pmon = Fixtures::getInstance().monitoringDefinition2;
		auto& param = dynamic_cast<Parameter<uint32_t>&>(pmon.monitoredParameter.get());

		param.setValue(10);
		REQUIRE(param.getValue() == 10);

		for (int i = 0; i < TestCheckCount; i++) {
			pmon.performCheck();
		}
		CHECK(pmon.getCheckingStatus() == PMON::AboveHighLimit);
		CHECK(pmon.getRepetitionCounter() == TestCheckCount);

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("Repetition Counter Resets on Status Change") {
		initialiseParameterMonitoringDefinitions();
		auto& pmon = Fixtures::getInstance().monitoringDefinition2;
		auto& param = dynamic_cast<Parameter<uint32_t>&>(pmon.monitoredParameter.get());

		param.setValue(5);
		for (int i = 0; i < TestCheckCount; i++) {
			pmon.performCheck();
		}
		CHECK(pmon.getCheckingStatus() == PMON::WithinLimits);
		CHECK(pmon.getRepetitionCounter() == TestCheckCount);

		param.setValue(5);
		for (int i = 0; i < TestCheckCount; i++) {
			pmon.performCheck();
		}
		CHECK(pmon.getRepetitionCounter() == 2 * TestCheckCount);

		param.setValue(1);
		for (int i = 0; i < TestCheckCount; i++) {
			pmon.performCheck();
		}
		CHECK(pmon.getCheckingStatus() == PMON::BelowLowLimit);
		CHECK(pmon.getRepetitionCounter() == TestCheckCount);

		param.setValue(1);
		for (int i = 0; i < TestCheckCount; i++) {
			pmon.performCheck();
		}
		CHECK(pmon.getRepetitionCounter() == 2 * TestCheckCount);

		param.setValue(10);
		for (int i = 0; i < TestCheckCount; i++) {
			pmon.performCheck();
		}
		CHECK(pmon.getCheckingStatus() == PMON::AboveHighLimit);
		CHECK(pmon.getRepetitionCounter() == TestCheckCount);

		param.setValue(5);
		for (int i = 0; i < TestCheckCount; i++) {
			pmon.performCheck();
		}
		CHECK(pmon.getCheckingStatus() == PMON::WithinLimits);
		CHECK(pmon.getRepetitionCounter() == TestCheckCount);

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("Continuous Monitoring Within Limits") {
		initialiseParameterMonitoringDefinitions();
		auto& pmon = Fixtures::getInstance().monitoringDefinition2;
		auto* param = dynamic_cast<Parameter<uint32_t>*>(&pmon.monitoredParameter.get());
		REQUIRE(param != nullptr);

		constexpr PMONRepetitionNumber repetitionNumber = 1;
		pmon.setRepetitionNumber(repetitionNumber);
		const auto lowLimit = static_cast<uint32_t>(pmon.getLowLimit());
		const auto highLimit = static_cast<uint32_t>(pmon.getHighLimit());

		for (auto value = lowLimit; value <= highLimit; ++value) {
			param->setValue(value);
			pmon.performCheck();
			CHECK(pmon.getCheckingStatus() == PMON::WithinLimits);
		}

		param->setValue(lowLimit - 1);
		pmon.performCheck();
		CHECK(pmon.getCheckingStatus() == PMON::BelowLowLimit);

		param->setValue(highLimit + 1);
		pmon.performCheck();
		CHECK(pmon.getCheckingStatus() == PMON::AboveHighLimit);

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("NaN value or limit") {
		constexpr PMONRepetitionNumber establishOnEveryCheck = 1;
		Parameter<float> param(std::numeric_limits<float>::quiet_NaN());
		PMONLimitCheck pmon(6, establishOnEveryCheck, 2, 1, 9, 2);
		pmon.monitoredParameter = etl::reference_wrapper<ParameterBase>(param);

		pmon.performCheck();
		CHECK(pmon.getCheckingStatus() == PMON::Invalid);

		param.setValue(5);
		pmon.setHighLimit(std::numeric_limits<PMONLimit>::quiet_NaN());
		pmon.performCheck();
		CHECK(pmon.getCheckingStatus() == PMON::Invalid);
		CHECK(pmon.getRepetitionCounter() == 2);

		ServiceTests::reset();
		Services.reset();
	}
}

TEST_CASE("Expected Value Check Behavior") {
	SECTION("Value matches expected value") {
		initialiseParameterMonitoringDefinitions();
		auto& pmon = Fixtures::getInstance().monitoringDefinition1;
		auto& param = dynamic_cast<Parameter<uint16_t>&>(pmon.monitoredParameter.get());

		param.setValue(10);
		pmon.setMask(0xFF);

		for (int i = 0; i < TestCheckCount; i++) {
			pmon.performCheck();
		}
		CHECK(pmon.getCheckingStatus() == PMON::ExpectedValue);
		CHECK(pmon.getRepetitionCounter() == TestCheckCount);

		pmon.performCheck();
		CHECK(pmon.getRepetitionCounter() == TestCheckCount + 1);

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("Value does not match expected value") {
		initialiseParameterMonitoringDefinitions();
		auto& pmon = Fixtures::getInstance().monitoringDefinition1;
		auto& param = dynamic_cast<Parameter<uint16_t>&>(pmon.monitoredParameter.get());

		param.setValue(5);
		pmon.setMask(0xFF);

		for (int i = 0; i < TestCheckCount; i++) {
			pmon.performCheck();
		}
		CHECK(pmon.getCheckingStatus() == PMON::UnexpectedValue);
		CHECK(pmon.getRepetitionCounter() == TestCheckCount);

		pmon.performCheck();
		CHECK(pmon.getRepetitionCounter() == TestCheckCount + 1);

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("Status Changes from Unexpected to Expected") {
		initialiseParameterMonitoringDefinitions();
		auto& pmon = Fixtures::getInstance().monitoringDefinition1;
		auto& param = dynamic_cast<Parameter<uint16_t>&>(pmon.monitoredParameter.get());

		param.setValue(5);
		pmon.setMask(0xFF);

		for (int i = 0; i < TestCheckCount; i++) {
			pmon.performCheck();
		}
		CHECK(pmon.getCheckingStatus() == PMON::UnexpectedValue);
		CHECK(pmon.getRepetitionCounter() == TestCheckCount);

		param.setValue(10);
		for (int i = 0; i < TestCheckCount; i++) {
			pmon.performCheck();
		}
		CHECK(pmon.getCheckingStatus() == PMON::ExpectedValue);
		CHECK(pmon.getRepetitionCounter() == TestCheckCount);
		ServiceTests::reset();
		Services.reset();
	}

	SECTION("Repetition Counter Resets on Status Change") {
		initialiseParameterMonitoringDefinitions();
		auto& pmon = Fixtures::getInstance().monitoringDefinition1;
		auto& param = dynamic_cast<Parameter<uint16_t>&>(pmon.monitoredParameter.get());

		param.setValue(10);
		pmon.setMask(0xFF);

		for (int i = 0; i < TestCheckCount; i++) {
			pmon.performCheck();
		}
		CHECK(pmon.getCheckingStatus() == PMON::ExpectedValue);
		CHECK(pmon.getRepetitionCounter() == TestCheckCount);

		param.setValue(5);
		for (int i = 0; i < TestCheckCount; i++) {
			pmon.performCheck();
		}
		CHECK(pmon.getCheckingStatus() == PMON::UnexpectedValue);
		CHECK(pmon.getRepetitionCounter() == TestCheckCount);

		param.setValue(10);
		for (int i = 0; i < TestCheckCount; i++) {
			pmon.performCheck();
		}
		CHECK(pmon.getCheckingStatus() == PMON::ExpectedValue);
		CHECK(pmon.getRepetitionCounter() == TestCheckCount);

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("Edge Cases for Parameter Values") {
		initialiseParameterMonitoringDefinitions();
		auto& pmon = Fixtures::getInstance().monitoringDefinition1;
		auto& param = dynamic_cast<Parameter<uint16_t>&>(pmon.monitoredParameter.get());

		param.setValue(0);
		pmon.setMask(0xFF);

		for (int i = 0; i < TestCheckCount; i++) {
			pmon.performCheck();
		}
		CHECK(pmon.getCheckingStatus() == PMON::UnexpectedValue);
		CHECK(pmon.getRepetitionCounter() == TestCheckCount);

		param.setValue(255);
		for (int i = 0; i < TestCheckCount; i++) {
			pmon.performCheck();
		}
		CHECK(pmon.getCheckingStatus() == PMON::UnexpectedValue);
		CHECK(pmon.getRepetitionCounter() == 2 * TestCheckCount);

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("Mask with zeros (no bits set)") {
		initialiseParameterMonitoringDefinitions();
		auto& pmon = Fixtures::getInstance().monitoringDefinition1;
		auto& param = dynamic_cast<Parameter<uint16_t>&>(pmon.monitoredParameter.get());

		param.setValue(10);
		pmon.setMask(0x00);

		for (int i = 0; i < TestCheckCount; i++) {
			pmon.performCheck();
		}
		CHECK(pmon.getCheckingStatus() == PMON::UnexpectedValue);
		CHECK(pmon.getRepetitionCounter() == TestCheckCount);

		param.setValue(5);
		for (int i = 0; i < TestCheckCount; i++) {
			pmon.performCheck();
		}
		CHECK(pmon.getCheckingStatus() == PMON::UnexpectedValue);
		CHECK(pmon.getRepetitionCounter() == 2 * TestCheckCount);

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("Mask with some bits set to zero") {
		initialiseParameterMonitoringDefinitions();
		auto& pmon = Fixtures::getInstance().monitoringDefinition1;
		auto& param = dynamic_cast<Parameter<uint16_t>&>(pmon.monitoredParameter.get());

		param.setValue(0xFF);
		pmon.setMask(0b1111'0000);
		pmon.setExpectedValue(0b1111'0000);

		for (int i = 0; i < TestCheckCount; i++) {
			pmon.performCheck();
		}
		CHECK(pmon.getCheckingStatus() == PMON::ExpectedValue);
		CHECK(pmon.getRepetitionCounter() == TestCheckCount);

		param.setValue(0b0000'1111);
		for (int i = 0; i < TestCheckCount; i++) {
			pmon.performCheck();
		}
		CHECK(pmon.getCheckingStatus() == PMON::UnexpectedValue);
		CHECK(pmon.getRepetitionCounter() == TestCheckCount);

		ServiceTests::reset();
		Services.reset();
	}
}

TEST_CASE("Delta Check Perform Check") {
	SECTION("Delta threshold checks including negative delta") {
		initialiseParameterMonitoringDefinitions();
		auto& pmon = Fixtures::getInstance().monitoringDefinition3;
		auto& param = dynamic_cast<Parameter<uint32_t>&>(pmon.monitoredParameter.get());

		param.setValue(10);
		ServiceTests::setMockTime(UTCTimestamp(2024, 4, 10, 10, 15, 0));
		pmon.performCheck();

		CHECK(pmon.getCheckingStatus() == PMON::Invalid);
		CHECK(pmon.getRepetitionCounter() == 1);

		uint16_t prevValue = 0;
		for (int i = 0; i < TestCheckCount; i++) {
			ServiceTests::setMockTime(CheckMockTimes[i]);
			prevValue += 180;
			param.setValue(prevValue);
			pmon.performCheck();
		}
		CHECK(pmon.getCheckingStatus() == PMON::AboveHighThreshold);
		CHECK(pmon.getRepetitionCounter() == TestCheckCount);

		ServiceTests::setMockTime(UTCTimestamp(2024, 4, 10, 10, 15, 30));
		param.setValue(5);
		UTCTimestamp mockTime = CheckMockTimes.back();
		for (int i = 0; i < TestCheckCount; i++) {
			mockTime += CheckInterval;
			ServiceTests::setMockTime(mockTime);
			prevValue -= 180;
			param.setValue(prevValue);
			pmon.performCheck();
		}
		CHECK(pmon.getCheckingStatus() == PMON::BelowLowThreshold);
		CHECK(pmon.getRepetitionCounter() == TestCheckCount);

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("Repetition Counter Behavior") {
		initialiseParameterMonitoringDefinitions();
		auto& pmon = Fixtures::getInstance().monitoringDefinition3;
		auto& param = dynamic_cast<Parameter<uint32_t>&>(pmon.monitoredParameter.get());

		param.setValue(10);
		ServiceTests::setMockTime(UTCTimestamp(2024, 4, 10, 10, 15, 0));
		pmon.performCheck();
		CHECK(pmon.getNextCheckingStatus() == PMON::Invalid);
		CHECK(pmon.getRepetitionCounter() == 1);

		ServiceTests::setMockTime(UTCTimestamp(2024, 4, 10, 10, 15, 15));
		param.setValue(23);
		pmon.performCheck();
		CHECK(pmon.getNextCheckingStatus() == PMON::BelowLowThreshold);
		CHECK(pmon.getRepetitionCounter() == 1);

		ServiceTests::setMockTime(UTCTimestamp(2024, 4, 10, 10, 15, 30));
		param.setValue(50);
		pmon.performCheck();
		CHECK(pmon.getNextCheckingStatus() == PMON::BelowLowThreshold);
		CHECK(pmon.getRepetitionCounter() == 2);

		ServiceTests::setMockTime(UTCTimestamp(2024, 4, 10, 10, 15, 45));
		param.setValue(100);
		pmon.performCheck();
		CHECK(pmon.getNextCheckingStatus() == PMON::WithinThreshold);
		CHECK(pmon.getRepetitionCounter() == 1);

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("Repetition Counter Resets on Status Change") {
		initialiseParameterMonitoringDefinitions();
		auto& pmon = Fixtures::getInstance().monitoringDefinition3;
		auto& param = dynamic_cast<Parameter<uint32_t>&>(pmon.monitoredParameter.get());

		param.setValue(10);
		ServiceTests::setMockTime(UTCTimestamp(2024, 4, 10, 10, 15, 0));
		pmon.performCheck();
		CHECK(pmon.getCheckingStatus() == PMON::Invalid);
		CHECK(pmon.getRepetitionCounter() == 1);

		param.setValue(20);
		for (int i = 0; i < TestCheckCount; i++) {
			ServiceTests::setMockTime(CheckMockTimes[i]);
			pmon.performCheck();
		}
		CHECK(pmon.getCheckingStatus() == PMON::BelowLowThreshold);
		CHECK(pmon.getRepetitionCounter() == TestCheckCount);

		
		UTCTimestamp withinThresholdTime = CheckMockTimes.back();
		withinThresholdTime += CheckInterval;
		ServiceTests::setMockTime(withinThresholdTime);
			
		param.setValue(140);
		pmon.performCheck();
		
		CHECK(pmon.getNextCheckingStatus() == PMON::WithinThreshold);
		CHECK(pmon.getRepetitionCounter() == 1);

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("NaN value, delta or threshold") {
		constexpr PMONRepetitionNumber establishOnEveryCheck = 1;
		Parameter<float> param(10);
		PMONDeltaCheck pmon(9, establishOnEveryCheck, 5, 3, 3, 11, 4);
		pmon.monitoredParameter = etl::reference_wrapper<ParameterBase>(param);

		ServiceTests::setMockTime(UTCTimestamp(2024, 4, 10, 10, 15, 0));
		pmon.performCheck();

		ServiceTests::setMockTime(UTCTimestamp(2024, 4, 10, 10, 15, 15));
		param.setValue(std::numeric_limits<float>::quiet_NaN());
		pmon.performCheck();
		CHECK(pmon.getCheckingStatus() == PMON::Invalid);

		ServiceTests::setMockTime(UTCTimestamp(2024, 4, 10, 10, 15, 30));
		param.setValue(100);
		pmon.performCheck();
		CHECK(pmon.getCheckingStatus() == PMON::Invalid);

		ServiceTests::setMockTime(UTCTimestamp(2024, 4, 10, 10, 15, 45));
		param.setValue(190);
		pmon.performCheck();
		CHECK(pmon.getCheckingStatus() == PMON::WithinThreshold);

		pmon.performCheck();
		CHECK(pmon.getCheckingStatus() == PMON::Invalid);

		param.setValue(200);
		pmon.performCheck();
		CHECK(pmon.getCheckingStatus() == PMON::Invalid);

		ServiceTests::setMockTime(UTCTimestamp(2024, 4, 10, 10, 15, 30));
		param.setValue(125);
		pmon.performCheck();
		CHECK(pmon.getCheckingStatus() == PMON::Invalid);

		ServiceTests::setMockTime(UTCTimestamp(2024, 4, 10, 10, 16, 0));
		param.setValue(280);
		pmon.setHighDeltaThreshold(std::numeric_limits<DeltaThreshold>::quiet_NaN());
		pmon.performCheck();
		CHECK(pmon.getCheckingStatus() == PMON::Invalid);
		CHECK(pmon.getRepetitionCounter() == 4);

		ServiceTests::reset();
		Services.reset();
	}
}

/**
 * Enables the parameter monitoring function, so that checkAll performs the checks (see 6.12.3.5.1 of the standard)
 */
void enableParameterMonitoringFunction() {
	Message enableFunctionRequest(OnBoardMonitoringService::ServiceType,
	                              OnBoardMonitoringService::EnableParameterMonitoringFunctions, Message::TC, 0);
	MessageParser::execute(enableFunctionRequest);
}

/**
 * Disables the parameter monitoring function, so that checkAll performs no checks (see 6.12.3.5.2 of the standard)
 */
void disableParameterMonitoringFunction() {
	Message disableFunctionRequest(OnBoardMonitoringService::ServiceType,
	                               OnBoardMonitoringService::DisableParameterMonitoringFunctions, Message::TC,
	                               ApplicationId);
	MessageParser::execute(disableFunctionRequest);
}

TEST_CASE("Check All Behavior") {
    SECTION("monitoringDefinition1 and 2 enabled") {
        initialiseParameterMonitoringDefinitions();
        auto& pmon1 = onBoardMonitoringService.getPMONDefinition(0).get();
    	auto& pmonExpected = static_cast<PMONExpectedValueCheck&>(pmon1);
        auto& pmon2 = onBoardMonitoringService.getPMONDefinition(1).get();
    	auto& pmonLimit = static_cast<PMONLimitCheck&>(pmon2);
        auto& pmon3 = onBoardMonitoringService.getPMONDefinition(2).get();
    	auto& pmonDelta = static_cast<PMONDeltaCheck&>(pmon3);

        auto& param1 = dynamic_cast<Parameter<uint16_t>&>(pmon1.monitoredParameter.get());
        auto& param2 = dynamic_cast<Parameter<uint32_t>&>(pmon2.monitoredParameter.get());
        auto& param3 = dynamic_cast<Parameter<uint32_t>&>(pmon3.monitoredParameter.get());

        param1.setValue(10);
		pmonExpected.setMask(0xFF);
        param2.setValue(5);
    	pmonLimit.setMonitoringEnabled(true);
        param3.setValue(100);

    	CHECK(pmonExpected.getCheckingStatus() == PMON::Unchecked);
    	CHECK(pmonLimit.getCheckingStatus() == PMON::Unchecked);
    	CHECK(pmonDelta.getCheckingStatus() == PMON::Unchecked);

    	for (int i = 0; i < TestCheckCount; i++) {
    		onBoardMonitoringService.checkAll();
    	}

    	CHECK(pmonExpected.getCheckingStatus() == PMON::ExpectedValue);
    	CHECK(pmonLimit.getCheckingStatus() == PMON::WithinLimits);
    	CHECK(pmonDelta.getCheckingStatus() == PMON::Unchecked);

        ServiceTests::reset();
        Services.reset();
    }

	SECTION("Monitoring definitions initially disabled, then enabled") {
    	initialiseParameterMonitoringDefinitions();
    	auto& pmon1 = onBoardMonitoringService.getPMONDefinition(0).get();
    	auto& pmonExpected = static_cast<PMONExpectedValueCheck&>(pmon1);
    	auto& pmon2 = onBoardMonitoringService.getPMONDefinition(1).get();
    	auto& pmonLimit = static_cast<PMONLimitCheck&>(pmon2);

    	auto& param1 = dynamic_cast<Parameter<uint16_t>&>(pmon1.monitoredParameter.get());
    	auto& param2 = dynamic_cast<Parameter<uint32_t>&>(pmon2.monitoredParameter.get());

    	param1.setValue(10);
		pmonExpected.setMask(0xFF);
    	param2.setValue(5);
    	pmonExpected.setMonitoringEnabled(false);
    	pmonLimit.setMonitoringEnabled(false);

    	onBoardMonitoringService.checkAll();

    	CHECK(pmonExpected.getCheckingStatus() == PMON::Unchecked);
    	CHECK(pmonLimit.getCheckingStatus() == PMON::Unchecked);

    	pmonExpected.setMonitoringEnabled(true);
    	pmonLimit.setMonitoringEnabled(true);

    	for (int i = 0; i < TestCheckCount; i++) {
    		onBoardMonitoringService.checkAll();
    	}

    	CHECK(pmonExpected.getCheckingStatus() == PMON::ExpectedValue);
    	CHECK(pmonLimit.getCheckingStatus() == PMON::WithinLimits);

    	ServiceTests::reset();
    	Services.reset();
    }

	SECTION("Multiple consecutive calls to checkAll") {
    	initialiseParameterMonitoringDefinitions();
    	auto& pmon1 = onBoardMonitoringService.getPMONDefinition(0).get();
    	auto& pmonExpected = static_cast<PMONExpectedValueCheck&>(pmon1);

    	auto& param1 = dynamic_cast<Parameter<uint16_t>&>(pmon1.monitoredParameter.get());

    	param1.setValue(10);
    	pmonExpected.setMask(0xFF);

    	for (int i = 0; i < TestCheckCount; i++) {
    		onBoardMonitoringService.checkAll();
    	}    	CHECK(pmonExpected.getCheckingStatus() == PMON::ExpectedValue);

    	param1.setValue(5);
    	for (int i = 0; i < TestCheckCount; i++) {
    		onBoardMonitoringService.checkAll();
    	}
    	CHECK(pmonExpected.getCheckingStatus() == PMON::UnexpectedValue);

    	param1.setValue(10);
    	for (int i = 0; i < TestCheckCount; i++) {
    		onBoardMonitoringService.checkAll();
    	}
    	CHECK(pmonExpected.getCheckingStatus() == PMON::ExpectedValue);

    	ServiceTests::reset();
    	Services.reset();
    }
}

TEST_CASE("Parameter Monitoring Function Control", "[service][st12]") {
    SECTION("Enable Parameter Monitoring Function") {
        Message request(OnBoardMonitoringService::ServiceType, 
                       OnBoardMonitoringService::EnableParameterMonitoringFunctions, 
                       Message::TC, 
                       0);
        
        // Ensure function starts enabled
        CHECK(onBoardMonitoringService.getParameterMonitoringFunctionStatus() == true);
        disableParameterMonitoringFunction();
        REQUIRE(onBoardMonitoringService.getParameterMonitoringFunctionStatus() == false);
        
        MessageParser::execute(request);
        
        CHECK(ServiceTests::count() == 0);
        CHECK(onBoardMonitoringService.getParameterMonitoringFunctionStatus() == true);
        
        ServiceTests::reset();
        Services.reset();
    }

    SECTION("Disable Parameter Monitoring Function") {
        Message request(OnBoardMonitoringService::ServiceType, 
                       OnBoardMonitoringService::DisableParameterMonitoringFunctions, 
                       Message::TC, 
                       0);
        
        REQUIRE(onBoardMonitoringService.getParameterMonitoringFunctionStatus() == true);
        
        MessageParser::execute(request);
        
        CHECK(ServiceTests::count() == 0);
        CHECK(onBoardMonitoringService.getParameterMonitoringFunctionStatus() == false);
        
        ServiceTests::reset();
        Services.reset();
    }

    SECTION("Invalid Message Type TC[12,15]") {
        Message request(OnBoardMonitoringService::ServiceType, 
                       OnBoardMonitoringService::CheckTransitionReport, // Invalid message type
                       Message::TC, 
                       0);
        
        disableParameterMonitoringFunction();
        bool initialStatus = onBoardMonitoringService.getParameterMonitoringFunctionStatus();
        
        onBoardMonitoringService.enableParameterMonitoringFunction(request);
        
        // Status should remain unchanged
        CHECK(onBoardMonitoringService.getParameterMonitoringFunctionStatus() == initialStatus);
        CHECK(ServiceTests::count() == 0);
        CHECK(ServiceTests::countThrownErrors(ErrorHandler::InternalErrorType::OtherMessageType) == 1);
        
        ServiceTests::reset();
        Services.reset();
    }

	SECTION("Invalid Message Type TC[12,16]") {
    	Message request(OnBoardMonitoringService::ServiceType,
					   OnBoardMonitoringService::CheckTransitionReport, // Invalid message type
					   Message::TC,
					   0);

    	bool initialStatus = onBoardMonitoringService.getParameterMonitoringFunctionStatus();

    	onBoardMonitoringService.disableParameterMonitoringFunction(request);

    	// Status should remain unchanged
    	CHECK(onBoardMonitoringService.getParameterMonitoringFunctionStatus() == initialStatus);
    	CHECK(ServiceTests::count() == 0);
    	CHECK(ServiceTests::countThrownErrors(ErrorHandler::InternalErrorType::OtherMessageType) == 1);

    	ServiceTests::reset();
    	Services.reset();
    }

	SECTION("Monitoring function status gates the parameter monitoring process") {
		initialiseParameterMonitoringDefinitions();
		auto& pmon = onBoardMonitoringService.getPMONDefinition(1).get();
		auto& pmonLimit = static_cast<PMONLimitCheck&>(pmon);
		auto& param = dynamic_cast<Parameter<uint32_t>&>(pmon.monitoredParameter.get());
		pmonLimit.setMonitoringEnabled(true);
		pmonLimit.setRepetitionNumber(1); // Establish a new checking status on every check
		param.setValue(15); // Above the high limit of 9

		// While the parameter monitoring function is disabled, no check is performed
		disableParameterMonitoringFunction();
		onBoardMonitoringService.checkAll();
		CHECK(pmonLimit.getCheckingStatus() == PMON::Unchecked);

		// Once the function is enabled, the out-of-limit value is detected
		enableParameterMonitoringFunction();
		onBoardMonitoringService.checkAll();
		CHECK(pmonLimit.getCheckingStatus() == PMON::AboveHighLimit);

		// Disabling the function stops the monitoring process, so the checking status is not updated any more
		disableParameterMonitoringFunction();
		param.setValue(5); // Back within the limits
		onBoardMonitoringService.checkAll();
		CHECK(pmonLimit.getCheckingStatus() == PMON::AboveHighLimit);

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("Enabling the function resets the enabled definitions") {
		constexpr ParameterId enabledPMONId = 1;
		constexpr ParameterId disabledPMONId = 2;
		constexpr PMONRepetitionNumber repetitionCounter = 3;
		constexpr PMONRepetitionNumber resetRepetitionCounter = 0;
		initialiseParameterMonitoringDefinitions();
		auto& enabledPMON = onBoardMonitoringService.getPMONDefinition(enabledPMONId).get();
		auto& disabledPMON = onBoardMonitoringService.getPMONDefinition(disabledPMONId).get();
		enabledPMON.setMonitoringEnabled(true);
		enabledPMON.setCheckingStatus(PMON::AboveHighLimit);
		enabledPMON.setRepetitionCounter(repetitionCounter);
		REQUIRE_FALSE(disabledPMON.isMonitoringEnabled());
		disabledPMON.setCheckingStatus(PMON::AboveHighThreshold);
		disabledPMON.setRepetitionCounter(repetitionCounter);

		enableParameterMonitoringFunction();

		CHECK(ServiceTests::hasNoErrors());
		CHECK(enabledPMON.getCheckingStatus() == PMON::Unchecked);
		CHECK(enabledPMON.getRepetitionCounter() == resetRepetitionCounter);
		CHECK(disabledPMON.getCheckingStatus() == PMON::AboveHighThreshold);
		CHECK(disabledPMON.getRepetitionCounter() == repetitionCounter);

		ServiceTests::reset();
		Services.reset();
	}
}

TEST_CASE("Report Status of each Parameter Monitoring Definition", "[service][st12]") {
	SECTION("Valid request produces a TM[12,14] status report") {
		initialiseParameterMonitoringDefinitions();
		onBoardMonitoringService.getPMONDefinition(1).get().setMonitoringEnabled(true);

		Message request(OnBoardMonitoringService::ServiceType,
		                OnBoardMonitoringService::ReportStatusOfParameterMonitoringDefinition, Message::TC, 0);
		MessageParser::execute(request);

		CHECK(ServiceTests::count() == 1);
		Message report = ServiceTests::get(0);
		CHECK(report.serviceType == OnBoardMonitoringService::ServiceType);
		CHECK(report.messageType == OnBoardMonitoringService::ParameterMonitoringDefinitionStatusReport);
		CHECK(report.readUint16() == 4);
		CHECK(report.read<ParameterId>() == 0);
		CHECK(report.readBoolean() == true); // Enabled by the fixture
		CHECK(report.read<ParameterId>() == 1);
		CHECK(report.readBoolean() == true); // Enabled above
		CHECK(report.read<ParameterId>() == 2);
		CHECK(report.readBoolean() == false);
		CHECK(report.read<ParameterId>() == 3);
		CHECK(report.readBoolean() == false);

		ServiceTests::reset();
		Services.reset();
	}
}

TEST_CASE("Report Out Of Limits", "[service][st12]") {
	SECTION("Valid request is accepted without generating a report yet") {
		initialiseParameterMonitoringDefinitions();

		Message request(OnBoardMonitoringService::ServiceType, OnBoardMonitoringService::ReportOutOfLimits,
		                Message::TC, 0);
		MessageParser::execute(request);

		// The TM[12,11] out-of-limits report generation is tracked in issue #334
		CHECK(ServiceTests::count() == 0);
		CHECK(ServiceTests::hasNoErrors());

		ServiceTests::reset();
		Services.reset();
	}
}

TEST_CASE("Event Raising", "[service][st12][st05]") {
	SECTION("Establishing an unexpected value raises the configured event") {
		initialiseParameterMonitoringDefinitions();
		auto& pmon = Fixtures::getInstance().monitoringDefinition1;
		auto* param = dynamic_cast<Parameter<uint16_t>*>(&pmon.monitoredParameter.get());
		REQUIRE(param != nullptr);

		pmon.setMonitoringEnabled(true);
		pmon.setMask(0xFF);
		param->setValue(5); // Differs from the expected value of 10

		for (int i = 0; i < TestCheckCount; i++) {
			pmon.performCheck();
		}
		CHECK(pmon.getCheckingStatus() == PMON::UnexpectedValue);

		// Establishing UnexpectedValue raises the configured event, with low severity in the test platform
		CHECK(ServiceTests::count() == 1);
		Message report = ServiceTests::get(0);
		CHECK(report.serviceType == EventReportService::ServiceType);
		CHECK(report.messageType == EventReportService::MessageType::LowSeverityAnomalyReport);
		CHECK(report.read<EventDefinitionId>() == pmon.getUnexpectedValueEvent());

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("Establishing an in-limits status does not raise an event") {
		initialiseParameterMonitoringDefinitions();
		auto& pmon = Fixtures::getInstance().monitoringDefinition2;
		auto* param = dynamic_cast<Parameter<uint32_t>*>(&pmon.monitoredParameter.get());
		REQUIRE(param != nullptr);

		pmon.setMonitoringEnabled(true);
		param->setValue(5); // Within the limits [2, 9]

		for (int i = 0; i < TestCheckCount; i++) {
			pmon.performCheck();
		}
		CHECK(pmon.getCheckingStatus() == PMON::WithinLimits);

		CHECK(ServiceTests::count() == 0);
		CHECK(ServiceTests::hasNoErrors());

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("Limit check raises the event configured for each limit") {
		initialiseParameterMonitoringDefinitions();
		auto& pmon = Fixtures::getInstance().monitoringDefinition2;
		auto* param = dynamic_cast<Parameter<uint32_t>*>(&pmon.monitoredParameter.get());
		REQUIRE(param != nullptr);

		pmon.setMonitoringEnabled(true);
		param->setValue(1); // Below the low limit of 2

		for (int i = 0; i < TestCheckCount; i++) {
			pmon.performCheck();
		}
		CHECK(pmon.getCheckingStatus() == PMON::BelowLowLimit);

		// The below-low-limit event of the fixture is informative in the test platform
		REQUIRE(ServiceTests::count() == 1);
		Message belowLowLimitReport = ServiceTests::get(0);
		CHECK(belowLowLimitReport.messageType == EventReportService::MessageType::InformativeEventReport);
		CHECK(belowLowLimitReport.read<EventDefinitionId>() == pmon.getBelowLowLimitEvent());

		param->setValue(15); // Above the high limit of 9
		for (int i = 0; i < TestCheckCount; i++) {
			pmon.performCheck();
		}
		CHECK(pmon.getCheckingStatus() == PMON::AboveHighLimit);

		// The above-high-limit event of the fixture has low severity in the test platform
		REQUIRE(ServiceTests::count() == 2);
		Message aboveHighLimitReport = ServiceTests::get(1);
		CHECK(aboveHighLimitReport.messageType == EventReportService::MessageType::LowSeverityAnomalyReport);
		CHECK(aboveHighLimitReport.read<EventDefinitionId>() == pmon.getAboveHighLimitEvent());

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("Delta check raises the configured event with the transition as auxiliary data") {
		initialiseParameterMonitoringDefinitions();
		auto& pmon = Fixtures::getInstance().monitoringDefinition3;
		auto* param = dynamic_cast<Parameter<uint32_t>*>(&pmon.monitoredParameter.get());
		REQUIRE(param != nullptr);

		pmon.setMonitoringEnabled(true);
		param->setValue(10);
		ServiceTests::setMockTime(UTCTimestamp(2024, 4, 10, 10, 15, 0));
		pmon.performCheck(); // No previous value, so the Invalid status is established

		// A delta of +180 per 15 seconds exceeds the high delta threshold of 11 per second
		uint32_t value = 10;
		for (const auto& mockTime: CheckMockTimes) {
			ServiceTests::setMockTime(mockTime);
			value += 180;
			param->setValue(value);
			pmon.performCheck();
		}
		CHECK(pmon.getCheckingStatus() == PMON::AboveHighThreshold);

		// The above-high-threshold event of the fixture has high severity in the test platform
		REQUIRE(ServiceTests::count() == 1);
		Message report = ServiceTests::get(0);
		CHECK(report.serviceType == EventReportService::ServiceType);
		CHECK(report.messageType == EventReportService::MessageType::HighSeverityAnomalyReport);
		CHECK(report.read<EventDefinitionId>() == pmon.getAboveHighThresholdEvent());

		// The auxiliary data describes the transition from Invalid (2) to AboveHighThreshold (10)
		etl::array<uint8_t, ECSSEventDataAuxiliaryMaxSize> eventData = {};
		report.readString(eventData.data(), ECSSEventDataAuxiliaryMaxSize);
		CHECK(strcmp(reinterpret_cast<const char*>(eventData.data()), "ID 9 from 2 to 10") == 0);

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("An event definition ID of 0 raises no event") {
		initialiseParameterMonitoringDefinitions();
		auto& pmon = Fixtures::getInstance().monitoringDefinition2;
		auto* param = dynamic_cast<Parameter<uint32_t>*>(&pmon.monitoredParameter.get());
		REQUIRE(param != nullptr);

		constexpr PMONRepetitionNumber repetitionNumber = 1;
		pmon.setMonitoringEnabled(true);
		pmon.setRepetitionNumber(repetitionNumber);
		pmon.setAboveHighLimitEvent(PMON::NoEventDefinitionId);
		param->setValue(static_cast<uint32_t>(pmon.getHighLimit()) + 1);

		pmon.performCheck();
		CHECK(pmon.getCheckingStatus() == PMON::AboveHighLimit);

		CHECK(ServiceTests::count() == 0);
		CHECK(ServiceTests::hasNoErrors());

		ServiceTests::reset();
		Services.reset();
	}
}

TEST_CASE("Transition List Management", "[service][st12]") {
	SECTION("Transition list updates correctly for Expected Value Check") {
		initialiseParameterMonitoringDefinitions();
		auto& pmon = Fixtures::getInstance().monitoringDefinition1;
		auto* param = dynamic_cast<Parameter<uint16_t>*>(&pmon.monitoredParameter.get());
		REQUIRE(param != nullptr);

		pmon.setMonitoringEnabled(true);
		param->setValue(10); // Expected value
		pmon.setMask(0xFF);

		// First transition: Unchecked -> ExpectedValue
		for (int i = 0; i < TestCheckCount; i++) {
			pmon.performCheck();
		}
		CHECK(pmon.getCheckTransitions()[0].first == PMON::Unchecked);
		CHECK(pmon.getCheckTransitions()[0].second == PMON::ExpectedValue);

		// Second transition: ExpectedValue -> UnexpectedValue
		param->setValue(5);
		for (int i = 0; i < TestCheckCount; i++) {
			pmon.performCheck();
		}
		// Check newest transition
		CHECK(pmon.getCheckTransitions()[1].first == PMON::ExpectedValue);
		CHECK(pmon.getCheckTransitions()[1].second == PMON::UnexpectedValue);
		// Check previous transition
		CHECK(pmon.getCheckTransitions()[0].first == PMON::Unchecked);
		CHECK(pmon.getCheckTransitions()[0].second == PMON::ExpectedValue);

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("Transition list updates correctly for Limit Check") {
		initialiseParameterMonitoringDefinitions();
		auto& pmon = Fixtures::getInstance().monitoringDefinition2;
		auto& param = dynamic_cast<Parameter<uint32_t>&>(pmon.monitoredParameter.get());

		pmon.setMonitoringEnabled(true);
		param.setValue(5); // Within limits

		// First transition: Unchecked -> WithinLimits
		for (int i = 0; i < TestCheckCount; i++) {
			pmon.performCheck();
		}
		CHECK(pmon.getCheckTransitions()[0].first == PMON::Unchecked);
		CHECK(pmon.getCheckTransitions()[0].second == PMON::WithinLimits);

		// Second transition: WithinLimits -> BelowLowLimit
		param.setValue(1);
		for (int i = 0; i < TestCheckCount; i++) {
			pmon.performCheck();
		}
		// Check newest transition
		CHECK(pmon.getCheckTransitions()[1].first == PMON::WithinLimits);
		CHECK(pmon.getCheckTransitions()[1].second == PMON::BelowLowLimit);
		// Check previous transition
		CHECK(pmon.getCheckTransitions()[0].first == PMON::Unchecked);
		CHECK(pmon.getCheckTransitions()[0].second == PMON::WithinLimits);

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("Transition list updates correctly for Delta Check") {
		initialiseParameterMonitoringDefinitions();
		auto& pmon = Fixtures::getInstance().monitoringDefinition3;
		auto& param = dynamic_cast<Parameter<uint32_t>&>(pmon.monitoredParameter.get());

		param.setValue(10);
		ServiceTests::setMockTime(UTCTimestamp(2024, 4, 10, 10, 15, 30));
		uint16_t prevValue = 0;
		for (const auto& mockTime: CheckMockTimes) {
			ServiceTests::setMockTime(mockTime);
			prevValue += 150;
			param.setValue(prevValue);
			pmon.performCheck();
		}
		CHECK(pmon.getCheckTransitions()[0].first == PMON::Invalid);
		CHECK(pmon.getCheckTransitions()[0].second == PMON::WithinThreshold);

		// Second transition: WithinThreshold -> AboveHighThreshold
		prevValue = 0;
		UTCTimestamp mockTime = CheckMockTimes.back();
		for (size_t i = 0; i < CheckMockTimes.size(); i++) {
			mockTime += CheckInterval;
			ServiceTests::setMockTime(mockTime);
			prevValue += 180;
			param.setValue(prevValue);
			pmon.performCheck();
		}
		// Check newest transition
		CHECK(pmon.getCheckTransitions()[1].first == PMON::WithinThreshold);
		CHECK(pmon.getCheckTransitions()[1].second == PMON::AboveHighThreshold);
		// Check previous transition
		CHECK(pmon.getCheckTransitions()[0].first == PMON::Invalid);
		CHECK(pmon.getCheckTransitions()[0].second == PMON::WithinThreshold);

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("Going back and forth past the list capacity keeps establishing statuses and raising events") {
		initialiseParameterMonitoringDefinitions();
		auto& pmon = Fixtures::getInstance().monitoringDefinition2;
		auto* param = dynamic_cast<Parameter<uint32_t>*>(&pmon.monitoredParameter.get());
		REQUIRE(param != nullptr);

		constexpr PMONRepetitionNumber repetitionNumber = 1;
		constexpr size_t numberOfTransitions = 100;
		pmon.setRepetitionNumber(repetitionNumber);
		const auto lowLimit = static_cast<uint32_t>(pmon.getLowLimit());
		const auto highLimit = static_cast<uint32_t>(pmon.getHighLimit());

		bool aboveHighLimit = false;
		size_t transitionsAboveHighLimit = 0;
		for (size_t transition = 0; transition < numberOfTransitions; transition++) {
			aboveHighLimit = not aboveHighLimit;
			param->setValue(aboveHighLimit ? highLimit + 1 : lowLimit);
			pmon.performCheck();
			CHECK(pmon.getCheckingStatus() == (aboveHighLimit ? PMON::AboveHighLimit : PMON::WithinLimits));
			if (aboveHighLimit) {
				transitionsAboveHighLimit++;
			}
		}

		CHECK(pmon.getCheckTransitions().size() == CheckTransitionListSize);
		CHECK(static_cast<size_t>(ServiceTests::countThrownErrors(ErrorHandler::PMONCheckTransitionsFull)) ==
		      numberOfTransitions - CheckTransitionListSize);
		CHECK(ServiceTests::count() == transitionsAboveHighLimit);

		ServiceTests::reset();
		Services.reset();
	}
}

