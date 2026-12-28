#include <Message.hpp>
#include <ServicePool.hpp>
#include <Services/OnBoardMonitoringService.hpp>
#include <catch2/catch_all.hpp>
#include <etl/array.h>
#include <limits>
#include "Helpers/LazyParameter.hpp"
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

static constexpr PMONDefinitionId ExpectedValueCheckId = 0;
static constexpr ParameterId ExpectedValueCheckMonitoredParameterId = 8;
static constexpr PMONDefinitionId LimitCheckId = 1;
static constexpr ParameterId LimitCheckMonitoredParameterId = 6;
static constexpr PMONDefinitionId DeltaCheckId = 2;
static constexpr ParameterId DeltaCheckMonitoredParameterId = 9;

struct Fixtures {
	PMONExpectedValueCheck monitoringDefinition1 =
	    PMONExpectedValueCheck(ExpectedValueCheckMonitoredParameterId, 5, 10, 8, EventReportService::Event::ParameterOutOfLimits);
	PMONLimitCheck monitoringDefinition2 = PMONLimitCheck(LimitCheckMonitoredParameterId, 5, 2, 1, 9, 2);
	PMONDeltaCheck monitoringDefinition3 = PMONDeltaCheck(DeltaCheckMonitoredParameterId, 5, 5, 3, 3, 11, 4);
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
	service.addPMONExpectedValueCheck(ExpectedValueCheckId, etl::ref(Fixtures::getInstance().monitoringDefinition1));
	service.addPMONLimitCheck(LimitCheckId, etl::ref(Fixtures::getInstance().monitoringDefinition2));
	service.addPMONDeltaCheck(DeltaCheckId, etl::ref(Fixtures::getInstance().monitoringDefinition3));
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
		etl::array<PMONDefinitionId, 3> PMONIds = {0, 1, 2};
		request.append<PMONDefinitionId>(PMONIds[0]);
		request.append<PMONDefinitionId>(PMONIds[1]);
		request.append<PMONDefinitionId>(PMONIds[2]);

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
		etl::array<PMONDefinitionId, 4> PMONIds = {0, 10, 1};
		request.append<PMONDefinitionId>(PMONIds[0]);
		request.append<PMONDefinitionId>(PMONIds[1]);
		request.append<PMONDefinitionId>(PMONIds[2]);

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
		constexpr PMONDefinitionId PMONId = 1;
		constexpr PMONRepetitionNumber repetitionCounter = 3;
		constexpr PMONRepetitionNumber resetRepetitionCounter = 0;
		auto& definition = onBoardMonitoringService.getPMONDefinition(PMONId).get();
		const PMONRepetitionNumber repetitionNumber = definition.getRepetitionNumber();
		definition.setRepetitionCounter(repetitionCounter);

		Message request(OnBoardMonitoringService::ServiceType,
		                OnBoardMonitoringService::MessageType::EnableParameterMonitoringDefinitions, Message::TC, ApplicationId);
		request.appendUint16(numberOfIds);
		request.append<PMONDefinitionId>(PMONId);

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
		etl::array<PMONDefinitionId, 3> PMONIds = {0, 1, 2};
		request.append<PMONDefinitionId>(PMONIds[0]);
		request.append<PMONDefinitionId>(PMONIds[1]);
		request.append<PMONDefinitionId>(PMONIds[2]);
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
		etl::array<PMONDefinitionId, 4> PMONIds = {0, 10, 1, 2};
		request.append<PMONDefinitionId>(PMONIds[0]);
		request.append<PMONDefinitionId>(PMONIds[1]);
		request.append<PMONDefinitionId>(PMONIds[2]);
		request.append<PMONDefinitionId>(PMONIds[3]);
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

static constexpr ParameterId ExistingParameterId = 0;
static constexpr ParameterId NonExistingParameterId = ECSSParameterCount + 1;
static constexpr PMONDefinitionId NewPMONId = 10;
static constexpr PMONDefinitionId SecondNewPMONId = 11;
static constexpr auto UnknownCheckType = static_cast<PMON::CheckType>(4);

static constexpr PMONRepetitionNumber NewRepetitionNumber = 7;
static constexpr PMONBitMask NewMask = 1;
static constexpr PMONExpectedValue NewExpectedValue = 2;
static constexpr EventDefinitionId NewUnexpectedValueEvent = 9;
static constexpr PMONLimit NewLowLimit = 4;
static constexpr EventDefinitionId NewBelowLowLimitEvent = 9;
static constexpr PMONLimit NewHighLimit = 10;
static constexpr EventDefinitionId NewAboveHighLimitEvent = 11;
static constexpr DeltaThreshold NewLowDeltaThreshold = 2;
static constexpr EventDefinitionId NewBelowLowThresholdEvent = 1;
static constexpr DeltaThreshold NewHighDeltaThreshold = 8;
static constexpr EventDefinitionId NewAboveHighThresholdEvent = 2;
static constexpr NumberOfConsecutiveDeltaChecks NewNumberOfConsecutiveDeltaChecks = 5;

static void appendCommonFields(Message& request, PMONDefinitionId PMONId, ParameterId monitoredParameterId, PMON::CheckType checkType) {
	request.append<PMONDefinitionId>(PMONId);
	request.append<ParameterId>(monitoredParameterId);
	request.append<PMONRepetitionNumber>(NewRepetitionNumber);
	request.append<PMON::CheckType>(checkType);
}

static void appendExpectedValueCheck(Message& request, PMONDefinitionId PMONId, ParameterId monitoredParameterId) {
	appendCommonFields(request, PMONId, monitoredParameterId, PMON::CheckType::ExpectedValue);
	request.append<PMONBitMask>(NewMask);
	request.append<PMONExpectedValue>(NewExpectedValue);
	request.append<EventDefinitionId>(NewUnexpectedValueEvent);
}

static void appendLimitCheck(Message& request, PMONDefinitionId PMONId, ParameterId monitoredParameterId, PMONLimit lowLimit, PMONLimit highLimit) {
	appendCommonFields(request, PMONId, monitoredParameterId, PMON::CheckType::Limit);
	request.append<PMONLimit>(lowLimit);
	request.append<EventDefinitionId>(NewBelowLowLimitEvent);
	request.append<PMONLimit>(highLimit);
	request.append<EventDefinitionId>(NewAboveHighLimitEvent);
}

static void appendDeltaCheck(Message& request, PMONDefinitionId PMONId, ParameterId monitoredParameterId, DeltaThreshold lowDeltaThreshold, DeltaThreshold highDeltaThreshold) {
	appendCommonFields(request, PMONId, monitoredParameterId, PMON::CheckType::Delta);
	request.append<DeltaThreshold>(lowDeltaThreshold);
	request.append<EventDefinitionId>(NewBelowLowThresholdEvent);
	request.append<DeltaThreshold>(highDeltaThreshold);
	request.append<EventDefinitionId>(NewAboveHighThresholdEvent);
	request.append<NumberOfConsecutiveDeltaChecks>(NewNumberOfConsecutiveDeltaChecks);
}

TEST_CASE("Add Parameter Monitoring Definitions") {
	SECTION("Valid Request to add Parameter Monitoring Definitions") {
		Message request =
		    Message(OnBoardMonitoringService::ServiceType,
		            OnBoardMonitoringService::MessageType::AddParameterMonitoringDefinitions, Message::TC, 0);
		uint16_t numberOfIds = 1;
		request.appendUint16(numberOfIds);
		PMONDefinitionId PMONId = 0;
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
		Message request =
		    Message(OnBoardMonitoringService::ServiceType,
		            OnBoardMonitoringService::MessageType::AddParameterMonitoringDefinitions, Message::TC, 0);
		request.appendUint16(2);
		appendExpectedValueCheck(request, NewPMONId, ExistingParameterId);
		appendDeltaCheck(request, SecondNewPMONId, NonExistingParameterId, NewLowDeltaThreshold, NewHighDeltaThreshold);

		MessageParser::execute(request);
		CHECK(ServiceTests::count() == 2);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::ParameterMonitoringListIsFull) == 2);
		ServiceTests::reset();
		Services.reset();
	}

	SECTION("Parameter Monitoring Definition already exists") {
		Message request =
		    Message(OnBoardMonitoringService::ServiceType,
		            OnBoardMonitoringService::MessageType::AddParameterMonitoringDefinitions, Message::TC, 0);
		request.appendUint16(2);
		appendExpectedValueCheck(request, NewPMONId, ExistingParameterId);
		appendExpectedValueCheck(request, NewPMONId, ExistingParameterId);

		MessageParser::execute(request);
		CHECK(ServiceTests::count() == 1);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::AddAlreadyExistingParameter) == 1);
		ServiceTests::reset();
		Services.reset();
	}

	SECTION("Add Parameter Monitoring Definition with a non-existing parameter") {
		Message request =
		    Message(OnBoardMonitoringService::ServiceType,
		            OnBoardMonitoringService::MessageType::AddParameterMonitoringDefinitions, Message::TC, 0);
		request.appendUint16(1);
		appendExpectedValueCheck(request, NewPMONId, NonExistingParameterId);

		MessageParser::execute(request);
		CHECK(ServiceTests::count() == 1);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::GetNonExistingParameterMonitoringDefinition) == 1);
		ServiceTests::reset();
		Services.reset();
	}

	SECTION("High limit is lower than low limit") {
		uint16_t numberOfIds = 1;
		PMONDefinitionId PMONId = 0;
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
		request.append<PMONDefinitionId>(PMONId);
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
		PMONDefinitionId PMONId = 0;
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
		request.append<PMONDefinitionId>(PMONId);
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

	SECTION("Valid Instructions After Rejected Instructions") {
		const PMONDefinitionId PMONIdWithNonExistingParameter = 10;
		const PMONDefinitionId PMONIdWithWrongLimits = 11;
		const PMONDefinitionId addedDeltaCheckId = 12;
		const PMONDefinitionId addedExpectedValueCheckId = 13;

		Message request =
		    Message(OnBoardMonitoringService::ServiceType,
		            OnBoardMonitoringService::MessageType::AddParameterMonitoringDefinitions, Message::TC, 0);
		request.appendUint16(5);
		appendLimitCheck(request, PMONIdWithNonExistingParameter, NonExistingParameterId, NewLowLimit, NewHighLimit);
		appendLimitCheck(request, PMONIdWithWrongLimits, ExistingParameterId, NewHighLimit, NewLowLimit);
		appendDeltaCheck(request, addedDeltaCheckId, ExistingParameterId, NewLowDeltaThreshold, NewHighDeltaThreshold);
		appendExpectedValueCheck(request, addedDeltaCheckId, ExistingParameterId);
		appendExpectedValueCheck(request, addedExpectedValueCheckId, ExistingParameterId);

		MessageParser::execute(request);

		CHECK(ServiceTests::count() == 3);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::GetNonExistingParameterMonitoringDefinition) == 1);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::HighLimitIsLowerThanLowLimit) == 1);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::AddAlreadyExistingParameter) == 1);
		CHECK(onBoardMonitoringService.getCount(PMONIdWithNonExistingParameter) == 0);
		CHECK(onBoardMonitoringService.getCount(PMONIdWithWrongLimits) == 0);
		REQUIRE(onBoardMonitoringService.getCount(addedDeltaCheckId) == 1);
		REQUIRE(onBoardMonitoringService.getCount(addedExpectedValueCheckId) == 1);

		auto& deltaCheck = dynamic_cast<PMONDeltaCheck&>(onBoardMonitoringService.getPMONDefinition(addedDeltaCheckId).get());
		CHECK(deltaCheck.getCheckType() == PMON::CheckType::Delta);
		CHECK(deltaCheck.getLowDeltaThreshold() == NewLowDeltaThreshold);
		CHECK(deltaCheck.getHighDeltaThreshold() == NewHighDeltaThreshold);

		auto& expectedValueCheck = dynamic_cast<PMONExpectedValueCheck&>(onBoardMonitoringService.getPMONDefinition(addedExpectedValueCheckId).get());
		CHECK(expectedValueCheck.getCheckType() == PMON::CheckType::ExpectedValue);
		CHECK(expectedValueCheck.getMask() == NewMask);
		CHECK(expectedValueCheck.getExpectedValue() == NewExpectedValue);

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("Unknown Check Type Stops The Request") {
		Message request =
		    Message(OnBoardMonitoringService::ServiceType,
		            OnBoardMonitoringService::MessageType::AddParameterMonitoringDefinitions, Message::TC, 0);
		request.appendUint16(2);
		appendCommonFields(request, NewPMONId, NonExistingParameterId, UnknownCheckType);
		appendLimitCheck(request, SecondNewPMONId, ExistingParameterId, NewLowLimit, NewHighLimit);

		MessageParser::execute(request);

		CHECK(ServiceTests::count() == 1);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::PMONCheckTypeInvalid) == 1);
		CHECK(onBoardMonitoringService.getCount(NewPMONId) == 0);
		CHECK(onBoardMonitoringService.getCount(SecondNewPMONId) == 0);

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("Request That Declares More Instructions Than It Contains") {
		Message request =
		    Message(OnBoardMonitoringService::ServiceType,
		            OnBoardMonitoringService::MessageType::AddParameterMonitoringDefinitions, Message::TC, 0);
		request.appendUint16(100);
		appendLimitCheck(request, NewPMONId, ExistingParameterId, NewLowLimit, NewHighLimit);

		MessageParser::execute(request);

		CHECK(ServiceTests::count() == 1);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::MessageTooShort) == 1);
		CHECK(onBoardMonitoringService.getCount(NewPMONId) == 1);

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("Request That Ends Inside An Instruction") {
		Message request =
		    Message(OnBoardMonitoringService::ServiceType,
		            OnBoardMonitoringService::MessageType::AddParameterMonitoringDefinitions, Message::TC, 0);
		request.appendUint16(2);
		appendLimitCheck(request, NewPMONId, ExistingParameterId, NewLowLimit, NewHighLimit);
		appendCommonFields(request, SecondNewPMONId, ExistingParameterId, PMON::CheckType::ExpectedValue);

		MessageParser::execute(request);

		CHECK(ServiceTests::count() == 1);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::MessageTooShort) == 1);
		CHECK(onBoardMonitoringService.getCount(NewPMONId) == 1);
		CHECK(onBoardMonitoringService.getCount(SecondNewPMONId) == 0);

		ServiceTests::reset();
		Services.reset();
	}
}

TEST_CASE("Delete Parameter Monitoring Definitions") {
	SECTION("Valid request to Delete Parameter Monitoring Definitions") {
		initialiseParameterMonitoringDefinitions();
		const uint16_t numberOfIds = 2;
		etl::array<PMONDefinitionId, numberOfIds> PMONIds = {2, 3};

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
		PMONDefinitionId PMONId = 0;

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

	SECTION("Reject telemetry without deleting a disabled definition") {
		initialiseParameterMonitoringDefinitions();
		REQUIRE_FALSE(onBoardMonitoringService.getPMONDefinition(LimitCheckId).get().isMonitoringEnabled());

		constexpr uint16_t numberOfIds = 1;

		Message request(OnBoardMonitoringService::ServiceType,
		                OnBoardMonitoringService::MessageType::DeleteParameterMonitoringDefinitions, Message::TM, ApplicationId);
		request.appendUint16(numberOfIds);
		request.append<PMONDefinitionId>(LimitCheckId);

		MessageParser::execute(request);

		CHECK(ServiceTests::countThrownErrors(ErrorHandler::OtherMessageType) == 1);
		CHECK(onBoardMonitoringService.getCount(LimitCheckId) == 1);

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("Request to delete a definition that does not exist") {
		initialiseParameterMonitoringDefinitions();
		constexpr uint16_t numberOfIds = 1;
		constexpr PMONDefinitionId NonExistingPMONId = NewPMONId;

		Message request(OnBoardMonitoringService::ServiceType,
		                OnBoardMonitoringService::MessageType::DeleteParameterMonitoringDefinitions, Message::TC, ApplicationId);
		request.appendUint16(numberOfIds);
		request.append<PMONDefinitionId>(NonExistingPMONId);

		MessageParser::execute(request);

		CHECK(ServiceTests::count() == 1);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::InvalidRequestToDeleteParameterMonitoringDefinition) == 1);

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("One valid and one invalid request to Delete Parameter Monitoring Definitions") {
		initialiseParameterMonitoringDefinitions();
		const uint16_t numberOfIds = 2;
		etl::array<PMONDefinitionId, numberOfIds> PMONIds = {0, 1};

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

Message addLimitCheckRequest(PMONDefinitionId PMONId, PMONLimit lowLimit, PMONLimit highLimit) {
	constexpr uint16_t numberOfIds = 1;
	constexpr ParameterId monitoredParameterId = 0;
	constexpr PMONRepetitionNumber repetitionNumber = 5;
	constexpr EventDefinitionId belowLowLimitEvent = 8;
	constexpr EventDefinitionId aboveHighLimitEvent = 10;

	Message request(OnBoardMonitoringService::ServiceType,
	                OnBoardMonitoringService::MessageType::AddParameterMonitoringDefinitions, Message::TC, ApplicationId);
	request.appendUint16(numberOfIds);
	request.append<PMONDefinitionId>(PMONId);
	request.append<ParameterId>(monitoredParameterId);
	request.append<PMONRepetitionNumber>(repetitionNumber);
	request.append<PMON::CheckType>(PMON::CheckType::Limit);
	request.append<PMONLimit>(lowLimit);
	request.append<EventDefinitionId>(belowLowLimitEvent);
	request.append<PMONLimit>(highLimit);
	request.append<EventDefinitionId>(aboveHighLimitEvent);
	return request;
}

TEST_CASE("Deleted Parameter Monitoring Definitions free their check storage") {
	constexpr PMONLimit limitRange = 10;

	SECTION("Adding after deleting all, more times than there are check slots") {
		constexpr PMONDefinitionId PMONId = 0;
		constexpr PMONLimit firstLowLimit = 0;
		constexpr PMONLimit additions = 40;
		constexpr uint16_t oneDefinition = 1;
		Message disableFunctionRequest(OnBoardMonitoringService::ServiceType,
		                               OnBoardMonitoringService::MessageType::DisableParameterMonitoringFunctions, Message::TC, ApplicationId);
		MessageParser::execute(disableFunctionRequest);
		for (PMONLimit lowLimit = firstLowLimit; lowLimit < firstLowLimit + additions; lowLimit++) {
			Message addRequest = addLimitCheckRequest(PMONId, lowLimit, lowLimit + limitRange);
			MessageParser::execute(addRequest);
			REQUIRE(onBoardMonitoringService.getCount(PMONId) == oneDefinition);
			REQUIRE(dynamic_cast<PMONLimitCheck&>(onBoardMonitoringService.getPMONDefinition(PMONId).get()).getLowLimit() == lowLimit);

			Message deleteAllRequest(OnBoardMonitoringService::ServiceType,
			                         OnBoardMonitoringService::MessageType::DeleteAllParameterMonitoringDefinitions, Message::TC, ApplicationId);
			MessageParser::execute(deleteAllRequest);
			REQUIRE(onBoardMonitoringService.isPMONListEmpty());
		}
		CHECK(ServiceTests::hasNoErrors());

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("A new definition takes a deleted one's slot and leaves the others intact") {
		constexpr PMONDefinitionId keptPMONId = 0;
		constexpr PMONDefinitionId deletedPMONId = 1;
		constexpr PMONDefinitionId newPMONId = 2;
		constexpr PMONLimit keptLowLimit = 10;
		constexpr PMONLimit deletedLowLimit = 30;
		constexpr PMONLimit newLowLimit = 50;
		constexpr uint16_t numberOfIds = 1;

		Message keptAddRequest = addLimitCheckRequest(keptPMONId, keptLowLimit, keptLowLimit + limitRange);
		MessageParser::execute(keptAddRequest);
		Message deletedAddRequest = addLimitCheckRequest(deletedPMONId, deletedLowLimit, deletedLowLimit + limitRange);
		MessageParser::execute(deletedAddRequest);
		const PMON* deletedSlot = &onBoardMonitoringService.getPMONDefinition(deletedPMONId).get();

		Message deleteRequest(OnBoardMonitoringService::ServiceType,
		                      OnBoardMonitoringService::MessageType::DeleteParameterMonitoringDefinitions, Message::TC, ApplicationId);
		deleteRequest.appendUint16(numberOfIds);
		deleteRequest.append<PMONDefinitionId>(deletedPMONId);
		MessageParser::execute(deleteRequest);

		Message newAddRequest = addLimitCheckRequest(newPMONId, newLowLimit, newLowLimit + limitRange);
		MessageParser::execute(newAddRequest);

		CHECK(ServiceTests::hasNoErrors());
		CHECK(&onBoardMonitoringService.getPMONDefinition(newPMONId).get() == deletedSlot);
		CHECK(dynamic_cast<PMONLimitCheck&>(onBoardMonitoringService.getPMONDefinition(newPMONId).get()).getLowLimit() == newLowLimit);
		CHECK(dynamic_cast<PMONLimitCheck&>(onBoardMonitoringService.getPMONDefinition(keptPMONId).get()).getLowLimit() == keptLowLimit);

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("Adding to a full list directly") {
		constexpr PMONDefinitionId unusedPMONId = 4;
		constexpr int expectedErrors = 1;
		constexpr uint16_t noDefinitions = 0;
		initialiseParameterMonitoringDefinitions();
		onBoardMonitoringService.addPMONLimitCheck(unusedPMONId, etl::ref(Fixtures::getInstance().monitoringDefinition2));

		CHECK(ServiceTests::countThrownErrors(ErrorHandler::InternalErrorType::MapFull) == expectedErrors);
		CHECK(onBoardMonitoringService.getCount(unusedPMONId) == noDefinitions);

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("Adding an existing ID directly") {
		constexpr int expectedErrors = 1;
		onBoardMonitoringService.addPMONLimitCheck(LimitCheckId, etl::ref(Fixtures::getInstance().monitoringDefinition2));
		onBoardMonitoringService.addPMONDeltaCheck(LimitCheckId, etl::ref(Fixtures::getInstance().monitoringDefinition3));

		CHECK(ServiceTests::countThrownErrors(ErrorHandler::InternalErrorType::DuplicateMapKey) == expectedErrors);
		CHECK(dynamic_cast<PMONLimitCheck*>(&onBoardMonitoringService.getPMONDefinition(LimitCheckId).get()) != nullptr);

		ServiceTests::reset();
		Services.reset();
	}
}

TEST_CASE("Modify Parameter Monitoring Definitions") {
	SECTION("Valid Request to Modify Parameter Monitoring Definitions") {
		initialiseParameterMonitoringDefinitions();
		uint16_t numberOfIds = 1;
		PMONDefinitionId PMONId = 1;
		ParameterId monitoredParameterId = 6;
		PMONRepetitionNumber repetitionNumber = 5;
		PMONLimit lowLimit = 4;
		PMONLimit highLimit = 10;
		EventDefinitionId belowLowLimitEvent = 9;
		EventDefinitionId aboveHighLimitEvent = 11;

		Message request = Message(OnBoardMonitoringService::ServiceType,
		                          OnBoardMonitoringService::MessageType::ModifyParameterMonitoringDefinitions, Message::TC, 0);
		request.appendUint16(numberOfIds);
		request.append<PMONDefinitionId>(PMONId);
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
		PMONDefinitionId PMONIdNotInList = 100;
		ParameterId monitoredParameterId = 7;
		PMONRepetitionNumber repetitionNumber = 5;
		PMONLimit lowLimit = 4;
		PMONLimit highLimit = 10;
		EventDefinitionId belowLowLimitEvent = 9;
		EventDefinitionId aboveHighLimitEvent = 11;

		Message request = Message(OnBoardMonitoringService::ServiceType,
		                          OnBoardMonitoringService::MessageType::ModifyParameterMonitoringDefinitions, Message::TC, 0);
		request.appendUint16(numberOfIds);
		request.append<PMONDefinitionId>(PMONIdNotInList);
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
		PMONDefinitionId existingPMONId = 1;
		ParameterId wrongMonitoredParameterId = 999;
		PMONRepetitionNumber repetitionNumber = 5;
		PMONLimit lowLimit = 4;
		PMONLimit highLimit = 10;
		EventDefinitionId belowLowLimitEvent = 9;
		EventDefinitionId aboveHighLimitEvent = 11;

		Message request = Message(OnBoardMonitoringService::ServiceType,
		                          OnBoardMonitoringService::MessageType::ModifyParameterMonitoringDefinitions, Message::TC, 0);
		request.appendUint16(numberOfIds);
		request.append<PMONDefinitionId>(existingPMONId);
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
		PMONDefinitionId PMONId = 1;
		ParameterId monitoredParameterId = 6;
		PMONRepetitionNumber repetitionNumber = 5;
		PMONLimit lowLimit = 10;
		PMONLimit highLimit = 4;
		EventDefinitionId belowLowLimitEvent = 9;
		EventDefinitionId aboveHighLimitEvent = 11;

		Message request = Message(OnBoardMonitoringService::ServiceType,
		                          OnBoardMonitoringService::MessageType::ModifyParameterMonitoringDefinitions, Message::TC, 0);
		request.appendUint16(numberOfIds);
		request.append<PMONDefinitionId>(PMONId);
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

	SECTION("Check Type Different From The One In The Definition") {
		initialiseParameterMonitoringDefinitions();
		auto& definition = dynamic_cast<PMONExpectedValueCheck&>(onBoardMonitoringService.getPMONDefinition(ExpectedValueCheckId).get());
		const PMONExpectedValueCheck definitionBefore = definition;

		Message request = Message(OnBoardMonitoringService::ServiceType,
		                          OnBoardMonitoringService::MessageType::ModifyParameterMonitoringDefinitions, Message::TC, 0);
		request.appendUint16(1);
		appendLimitCheck(request, ExpectedValueCheckId, ExpectedValueCheckMonitoredParameterId, NewLowLimit, NewHighLimit);

		MessageParser::execute(request);

		CHECK(ServiceTests::count() == 1);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::DifferentParameterMonitoringDefinitionAndCheckType) == 1);
		CHECK(definition.getRepetitionNumber() == definitionBefore.getRepetitionNumber());
		CHECK(definition.getExpectedValue() == definitionBefore.getExpectedValue());
		CHECK(definition.getMask() == definitionBefore.getMask());
		CHECK(definition.getUnexpectedValueEvent() == definitionBefore.getUnexpectedValueEvent());

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("High Threshold Is Lower Than Low Threshold") {
		initialiseParameterMonitoringDefinitions();
		uint16_t numberOfIds = 1;
		PMONDefinitionId PMONId = DeltaCheckId;
		ParameterId monitoredParameterId = DeltaCheckMonitoredParameterId;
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
		request.append<PMONDefinitionId>(PMONId);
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

	SECTION("Valid Instruction After Rejected Instructions") {
		initialiseParameterMonitoringDefinitions();
		PMONDefinitionId PMONIdNotInList = 100;
		ParameterId wrongMonitoredParameterId = 999;

		Message request = Message(OnBoardMonitoringService::ServiceType,
		                          OnBoardMonitoringService::MessageType::ModifyParameterMonitoringDefinitions, Message::TC, 0);
		request.appendUint16(7);
		appendExpectedValueCheck(request, PMONIdNotInList, ExpectedValueCheckMonitoredParameterId);
		appendLimitCheck(request, PMONIdNotInList, LimitCheckMonitoredParameterId, NewLowLimit, NewHighLimit);
		appendDeltaCheck(request, PMONIdNotInList, DeltaCheckMonitoredParameterId, NewLowDeltaThreshold, NewHighDeltaThreshold);
		appendLimitCheck(request, LimitCheckId, wrongMonitoredParameterId, NewLowLimit, NewHighLimit);
		appendLimitCheck(request, ExpectedValueCheckId, ExpectedValueCheckMonitoredParameterId, NewLowLimit, NewHighLimit);
		appendLimitCheck(request, LimitCheckId, LimitCheckMonitoredParameterId, NewHighLimit, NewLowLimit);
		appendDeltaCheck(request, DeltaCheckId, DeltaCheckMonitoredParameterId, NewLowDeltaThreshold, NewHighDeltaThreshold);

		MessageParser::execute(request);

		CHECK(ServiceTests::count() == 6);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::ModifyParameterNotInTheParameterMonitoringList) == 3);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::DifferentParameterMonitoringDefinitionAndMonitoredParameter) == 1);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::DifferentParameterMonitoringDefinitionAndCheckType) == 1);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::HighLimitIsLowerThanLowLimit) == 1);

		auto& baseDefinition = onBoardMonitoringService.getPMONDefinition(DeltaCheckId).get();
		auto& modifiedDefinition = dynamic_cast<PMONDeltaCheck&>(baseDefinition);

		CHECK(modifiedDefinition.getRepetitionNumber() == NewRepetitionNumber);
		CHECK(modifiedDefinition.getLowDeltaThreshold() == NewLowDeltaThreshold);
		CHECK(modifiedDefinition.getHighDeltaThreshold() == NewHighDeltaThreshold);

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("Rejected Instruction Leaves The Definition Unchanged") {
		initialiseParameterMonitoringDefinitions();
		auto& limitCheck = dynamic_cast<PMONLimitCheck&>(onBoardMonitoringService.getPMONDefinition(LimitCheckId).get());
		auto& deltaCheck = dynamic_cast<PMONDeltaCheck&>(onBoardMonitoringService.getPMONDefinition(DeltaCheckId).get());
		limitCheck.setRepetitionCounter(3);
		limitCheck.setCheckingStatus(PMON::WithinLimits);
		deltaCheck.setRepetitionCounter(3);
		deltaCheck.setCheckingStatus(PMON::WithinThreshold);
		const PMONLimitCheck limitCheckBefore = limitCheck;
		const PMONDeltaCheck deltaCheckBefore = deltaCheck;

		Message request = Message(OnBoardMonitoringService::ServiceType,
		                          OnBoardMonitoringService::MessageType::ModifyParameterMonitoringDefinitions, Message::TC, 0);
		request.appendUint16(2);
		appendLimitCheck(request, LimitCheckId, LimitCheckMonitoredParameterId, NewHighLimit, NewLowLimit);
		appendDeltaCheck(request, DeltaCheckId, DeltaCheckMonitoredParameterId, NewHighDeltaThreshold, NewLowDeltaThreshold);

		MessageParser::execute(request);

		CHECK(ServiceTests::count() == 2);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::HighLimitIsLowerThanLowLimit) == 1);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::HighThresholdIsLowerThanLowThreshold) == 1);
		CHECK(limitCheck.getRepetitionNumber() == limitCheckBefore.getRepetitionNumber());
		CHECK(limitCheck.getRepetitionCounter() == limitCheckBefore.getRepetitionCounter());
		CHECK(limitCheck.getCheckingStatus() == limitCheckBefore.getCheckingStatus());
		CHECK(deltaCheck.getRepetitionNumber() == deltaCheckBefore.getRepetitionNumber());
		CHECK(deltaCheck.getRepetitionCounter() == deltaCheckBefore.getRepetitionCounter());
		CHECK(deltaCheck.getCheckingStatus() == deltaCheckBefore.getCheckingStatus());

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("Unknown Check Type Stops The Request") {
		initialiseParameterMonitoringDefinitions();
		auto& definition = dynamic_cast<PMONLimitCheck&>(onBoardMonitoringService.getPMONDefinition(LimitCheckId).get());
		const PMONLimitCheck definitionBefore = definition;

		Message request = Message(OnBoardMonitoringService::ServiceType,
		                          OnBoardMonitoringService::MessageType::ModifyParameterMonitoringDefinitions, Message::TC, 0);
		request.appendUint16(2);
		appendCommonFields(request, LimitCheckId, LimitCheckMonitoredParameterId, UnknownCheckType);
		appendLimitCheck(request, LimitCheckId, LimitCheckMonitoredParameterId, NewLowLimit, NewHighLimit);

		MessageParser::execute(request);

		CHECK(ServiceTests::count() == 1);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::PMONCheckTypeInvalid) == 1);
		CHECK(definition.getRepetitionNumber() == definitionBefore.getRepetitionNumber());
		CHECK(definition.getLowLimit() == definitionBefore.getLowLimit());
		CHECK(definition.getHighLimit() == definitionBefore.getHighLimit());

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("Request That Declares More Instructions Than It Contains") {
		initialiseParameterMonitoringDefinitions();

		Message request = Message(OnBoardMonitoringService::ServiceType,
		                          OnBoardMonitoringService::MessageType::ModifyParameterMonitoringDefinitions, Message::TC, 0);
		request.appendUint16(100);
		appendLimitCheck(request, LimitCheckId, LimitCheckMonitoredParameterId, NewLowLimit, NewHighLimit);

		MessageParser::execute(request);

		CHECK(ServiceTests::count() == 1);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::MessageTooShort) == 1);
		CHECK(onBoardMonitoringService.getPMONDefinition(LimitCheckId).get().getRepetitionNumber() == NewRepetitionNumber);

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("Request That Ends Inside An Instruction") {
		initialiseParameterMonitoringDefinitions();
		auto& definition = dynamic_cast<PMONExpectedValueCheck&>(onBoardMonitoringService.getPMONDefinition(ExpectedValueCheckId).get());
		const PMONExpectedValueCheck definitionBefore = definition;

		Message request = Message(OnBoardMonitoringService::ServiceType,
		                          OnBoardMonitoringService::MessageType::ModifyParameterMonitoringDefinitions, Message::TC, 0);
		request.appendUint16(1);
		appendCommonFields(request, ExpectedValueCheckId, ExpectedValueCheckMonitoredParameterId, PMON::CheckType::ExpectedValue);

		MessageParser::execute(request);

		CHECK(ServiceTests::count() == 1);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::MessageTooShort) == 1);
		CHECK(definition.getRepetitionNumber() == definitionBefore.getRepetitionNumber());
		CHECK(definition.getExpectedValue() == definitionBefore.getExpectedValue());
		CHECK(definition.getMask() == definitionBefore.getMask());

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
		etl::array<PMONDefinitionId, 4> PMONIds = {0, 1, 2, 3};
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
		PMONDefinitionId PMONId = 5;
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
		etl::array<PMONDefinitionId, 2> PMONIds = {0, 5};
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
		for (const auto& mockTime: CheckMockTimes) {
			ServiceTests::setMockTime(mockTime);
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
		for (const auto& mockTime: CheckMockTimes) {
			ServiceTests::setMockTime(mockTime);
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

/**
 * A repetition number that establishes a new checking status on every check.
 */
constexpr PMONRepetitionNumber SingleCheckRepetitionNumber = 1;

/**
 * A maximum transition reporting delay that keeps the check transitions in the list for the whole test.
 */
constexpr uint16_t LongestTransitionReportingDelay = std::numeric_limits<uint16_t>::max();

/**
 * Adds the definitions of the fixtures, and leaves only the limit check enabled. The limit check establishes a new
 * checking status on every check and raises no events.
 * @return The limit check in the parameter monitoring list
 */
PMONLimitCheck& initialiseSingleLimitCheck() {
	initialiseParameterMonitoringDefinitions();
	onBoardMonitoringService.getPMONDefinition(ExpectedValueCheckId).get().setMonitoringEnabled(false);
	auto& limitCheck = dynamic_cast<PMONLimitCheck&>(onBoardMonitoringService.getPMONDefinition(LimitCheckId).get());
	limitCheck.setMonitoringEnabled(true);
	limitCheck.setRepetitionNumber(SingleCheckRepetitionNumber);
	limitCheck.setBelowLowLimitEvent(PMON::NoEventDefinitionId);
	limitCheck.setAboveHighLimitEvent(PMON::NoEventDefinitionId);
	return limitCheck;
}

/**
 * Sends a TC[12,10] request to report the out-of-limits.
 */
void requestOutOfLimitsReport() {
	Message request(OnBoardMonitoringService::ServiceType, OnBoardMonitoringService::ReportOutOfLimits, Message::TC, 0);
	MessageParser::execute(request);
}

/**
 * Sets the value of the monitored parameter of a definition that monitors a uint32_t parameter.
 */
void setMonitoredValue(PMON& pmon, uint32_t value) {
	dynamic_cast<Parameter<uint32_t>&>(pmon.monitoredParameter.get()).setValue(value);
}

/**
 * Performs a check of a definition that monitors a uint32_t parameter, at the given mock time and parameter value.
 */
void checkAt(PMON& pmon, const UTCTimestamp& time, uint32_t value) {
	ServiceTests::setMockTime(time);
	setMonitoredValue(pmon, value);
	pmon.performCheck();
}

/**
 * Reads a notification of a TM[12,11] or TM[12,12] report, and checks that it reports the expected transition of the
 * limit check of the fixtures.
 */
void checkLimitCheckNotification(Message& report, const PMON::PMONTransition& expectedTransition, PMONLimit limitCrossed) {
	CHECK(report.read<PMONDefinitionId>() == LimitCheckId);
	CHECK(report.read<ParameterId>() == LimitCheckMonitoredParameterId);
	CHECK(report.read<PMON::CheckType>() == PMON::CheckType::Limit);
	CHECK(report.readDouble() == expectedTransition.value);
	CHECK(report.read<PMONLimit>() == limitCrossed);
	CHECK(report.read<PMON::CheckingStatus>() == expectedTransition.previousStatus);
	CHECK(report.read<PMON::CheckingStatus>() == expectedTransition.currentStatus);
	CHECK(report.read<Time::DefaultCUC>() == expectedTransition.time);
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
		auto& pmonLimit = dynamic_cast<PMONLimitCheck&>(pmon);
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
		constexpr PMONDefinitionId enabledPMONId = 1;
		constexpr PMONDefinitionId disabledPMONId = 2;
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

	SECTION("The out-of-limits report has an out-of-limit parameter while the function is enabled") {
		auto& limitCheck = initialiseSingleLimitCheck();
		const auto aboveHighLimit = static_cast<uint32_t>(limitCheck.getHighLimit()) + 1;
		constexpr uint16_t disabledNotifications = 0;
		constexpr uint16_t enabledNotifications = 1;
		constexpr uint64_t numberOfReports = 2;
		onBoardMonitoringService.maximumTransitionReportingDelay = LongestTransitionReportingDelay;
		setMonitoredValue(limitCheck, aboveHighLimit);

		disableParameterMonitoringFunction();
		onBoardMonitoringService.checkAll();
		requestOutOfLimitsReport();
		enableParameterMonitoringFunction();
		onBoardMonitoringService.checkAll();
		requestOutOfLimitsReport();

		REQUIRE(ServiceTests::count() == numberOfReports);
		Message disabledReport = ServiceTests::get(0);
		CHECK(disabledReport.messageType == OnBoardMonitoringService::OutOfLimitsReport);
		CHECK(disabledReport.readUint16() == disabledNotifications);
		Message enabledReport = ServiceTests::get(1);
		CHECK(enabledReport.messageType == OnBoardMonitoringService::OutOfLimitsReport);
		CHECK(enabledReport.readUint16() == enabledNotifications);
		checkLimitCheckNotification(enabledReport,
		                            {PMON::Unchecked, PMON::AboveHighLimit, TimeGetter::getCurrentTimeDefaultCUC(),
		                             static_cast<double>(aboveHighLimit)},
		                            limitCheck.getHighLimit());

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("An event-action that disables the function stops the checks that follow it") {
		constexpr NumberOfEventActionDefinitions numberOfEventActions = 1;
		initialiseParameterMonitoringDefinitions();
		auto* expectedValueCheck =
		    dynamic_cast<PMONExpectedValueCheck*>(&onBoardMonitoringService.getPMONDefinition(ExpectedValueCheckId).get());
		auto* limitCheck = dynamic_cast<PMONLimitCheck*>(&onBoardMonitoringService.getPMONDefinition(LimitCheckId).get());
		REQUIRE(expectedValueCheck != nullptr);
		REQUIRE(limitCheck != nullptr);
		auto* expectedValueParameter = dynamic_cast<Parameter<uint16_t>*>(&expectedValueCheck->monitoredParameter.get());
		REQUIRE(expectedValueParameter != nullptr);
		expectedValueCheck->setMonitoringEnabled(true);
		expectedValueCheck->setRepetitionNumber(SingleCheckRepetitionNumber);
		expectedValueCheck->setMask(std::numeric_limits<PMONBitMask>::max());
		expectedValueParameter->setValue(static_cast<uint16_t>(expectedValueCheck->getExpectedValue() + 1));
		limitCheck->setMonitoringEnabled(true);
		limitCheck->setRepetitionNumber(SingleCheckRepetitionNumber);

		const Message disableFunction(OnBoardMonitoringService::ServiceType,
		                              OnBoardMonitoringService::DisableParameterMonitoringFunctions, Message::TC, ApplicationId);
		Message addEventAction(EventActionService::ServiceType, EventActionService::AddEventAction, Message::TC, ApplicationId);
		addEventAction.append<NumberOfEventActionDefinitions>(numberOfEventActions);
		addEventAction.append<ApplicationProcessId>(ApplicationId);
		addEventAction.append<EventDefinitionId>(expectedValueCheck->getUnexpectedValueEvent());
		addEventAction.appendString(MessageParser::compose(disableFunction));
		MessageParser::execute(addEventAction);
		Message enableEventAction(EventActionService::ServiceType, EventActionService::EnableEventAction, Message::TC, ApplicationId);
		enableEventAction.append<NumberOfEventActionDefinitions>(numberOfEventActions);
		enableEventAction.append<ApplicationProcessId>(ApplicationId);
		enableEventAction.append<EventDefinitionId>(expectedValueCheck->getUnexpectedValueEvent());
		MessageParser::execute(enableEventAction);
		REQUIRE(ServiceTests::hasNoErrors());
		REQUIRE(onBoardMonitoringService.getParameterMonitoringFunctionStatus());

		onBoardMonitoringService.checkAll();

		CHECK(expectedValueCheck->getCheckingStatus() == PMON::UnexpectedValue);
		CHECK_FALSE(onBoardMonitoringService.getParameterMonitoringFunctionStatus());
		CHECK(limitCheck->getCheckingStatus() == PMON::Unchecked);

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
		CHECK(report.read<PMONDefinitionId>() == 0);
		CHECK(report.readBoolean() == true); // Enabled by the fixture
		CHECK(report.read<PMONDefinitionId>() == 1);
		CHECK(report.readBoolean() == true); // Enabled above
		CHECK(report.read<PMONDefinitionId>() == 2);
		CHECK(report.readBoolean() == false);
		CHECK(report.read<PMONDefinitionId>() == 3);
		CHECK(report.readBoolean() == false);

		ServiceTests::reset();
		Services.reset();
	}
}

TEST_CASE("Report Out Of Limits", "[service][st12]") {
	SECTION("A report without check transitions has no notifications") {
		initialiseParameterMonitoringDefinitions();
		constexpr uint16_t numberOfNotifications = 0;

		requestOutOfLimitsReport();

		REQUIRE(ServiceTests::count() == 1);
		Message report = ServiceTests::get(0);
		CHECK(report.serviceType == OnBoardMonitoringService::ServiceType);
		CHECK(report.messageType == OnBoardMonitoringService::OutOfLimitsReport);
		CHECK(report.readUint16() == numberOfNotifications);
		CHECK(ServiceTests::hasNoErrors());

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("The report includes the transitions to out-of-limit statuses and keeps them in the list") {
		auto& limitCheck = initialiseSingleLimitCheck();
		const auto withinLimits = static_cast<uint32_t>(limitCheck.getLowLimit());
		const auto aboveHighLimit = static_cast<uint32_t>(limitCheck.getHighLimit()) + 1;
		const auto belowLowLimit = static_cast<uint32_t>(limitCheck.getLowLimit()) - 1;
		constexpr size_t numberOfTransitions = 4;
		constexpr uint16_t numberOfNotifications = 2;

		checkAt(limitCheck, CheckMockTimes[0], withinLimits);
		checkAt(limitCheck, CheckMockTimes[1], aboveHighLimit);
		checkAt(limitCheck, CheckMockTimes[2], belowLowLimit);
		checkAt(limitCheck, CheckMockTimes[3], withinLimits);
		requestOutOfLimitsReport();

		REQUIRE(ServiceTests::count() == 1);
		Message report = ServiceTests::get(0);
		CHECK(report.messageType == OnBoardMonitoringService::OutOfLimitsReport);
		CHECK(report.readUint16() == numberOfNotifications);
		checkLimitCheckNotification(report,
		                            {PMON::WithinLimits, PMON::AboveHighLimit, Time::DefaultCUC(CheckMockTimes[1]),
		                             static_cast<double>(aboveHighLimit)},
		                            limitCheck.getHighLimit());
		checkLimitCheckNotification(report,
		                            {PMON::AboveHighLimit, PMON::BelowLowLimit, Time::DefaultCUC(CheckMockTimes[2]),
		                             static_cast<double>(belowLowLimit)},
		                            limitCheck.getLowLimit());
		CHECK(limitCheck.getCheckTransitions().size() == numberOfTransitions);

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("An expected value check notification includes the mask and the expected value") {
		initialiseParameterMonitoringDefinitions();
		auto* expectedValueCheck =
		    dynamic_cast<PMONExpectedValueCheck*>(&onBoardMonitoringService.getPMONDefinition(ExpectedValueCheckId).get());
		REQUIRE(expectedValueCheck != nullptr);
		auto& param = dynamic_cast<Parameter<uint16_t>&>(expectedValueCheck->monitoredParameter.get());
		const auto unexpectedValue = static_cast<uint16_t>(expectedValueCheck->getExpectedValue() + 1);
		constexpr uint16_t numberOfNotifications = 1;
		expectedValueCheck->setRepetitionNumber(SingleCheckRepetitionNumber);
		expectedValueCheck->setUnexpectedValueEvent(PMON::NoEventDefinitionId);
		param.setValue(unexpectedValue);

		expectedValueCheck->performCheck();
		requestOutOfLimitsReport();

		REQUIRE(ServiceTests::count() == 1);
		Message report = ServiceTests::get(0);
		CHECK(report.readUint16() == numberOfNotifications);
		CHECK(report.read<PMONDefinitionId>() == ExpectedValueCheckId);
		CHECK(report.read<ParameterId>() == ExpectedValueCheckMonitoredParameterId);
		CHECK(report.read<PMON::CheckType>() == PMON::CheckType::ExpectedValue);
		CHECK(report.read<PMONBitMask>() == expectedValueCheck->getMask());
		CHECK(report.readDouble() == unexpectedValue);
		CHECK(report.read<PMONExpectedValue>() == expectedValueCheck->getExpectedValue());
		CHECK(report.read<PMON::CheckingStatus>() == PMON::Unchecked);
		CHECK(report.read<PMON::CheckingStatus>() == PMON::UnexpectedValue);
		CHECK(report.read<Time::DefaultCUC>() == TimeGetter::getCurrentTimeDefaultCUC());

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("A delta check notification includes the threshold crossed") {
		initialiseParameterMonitoringDefinitions();
		auto* deltaCheck = dynamic_cast<PMONDeltaCheck*>(&onBoardMonitoringService.getPMONDefinition(DeltaCheckId).get());
		REQUIRE(deltaCheck != nullptr);
		constexpr uint32_t initialValue = 10;
		const auto valueAboveHighThreshold =
		    initialValue + static_cast<uint32_t>((deltaCheck->getHighDeltaThreshold() + 1) * CheckInterval.count());
		constexpr uint16_t numberOfNotifications = 1;
		deltaCheck->setRepetitionNumber(SingleCheckRepetitionNumber);
		deltaCheck->setAboveHighThresholdEvent(PMON::NoEventDefinitionId);

		checkAt(*deltaCheck, CheckMockTimes[0], initialValue);
		checkAt(*deltaCheck, CheckMockTimes[1], valueAboveHighThreshold);
		requestOutOfLimitsReport();

		REQUIRE(ServiceTests::count() == 1);
		Message report = ServiceTests::get(0);
		CHECK(report.readUint16() == numberOfNotifications);
		CHECK(report.read<PMONDefinitionId>() == DeltaCheckId);
		CHECK(report.read<ParameterId>() == DeltaCheckMonitoredParameterId);
		CHECK(report.read<PMON::CheckType>() == PMON::CheckType::Delta);
		CHECK(report.readDouble() == valueAboveHighThreshold);
		CHECK(report.read<DeltaThreshold>() == deltaCheck->getHighDeltaThreshold());
		CHECK(report.read<PMON::CheckingStatus>() == PMON::Invalid);
		CHECK(report.read<PMON::CheckingStatus>() == PMON::AboveHighThreshold);
		CHECK(report.read<Time::DefaultCUC>() == Time::DefaultCUC(CheckMockTimes[1]));

		ServiceTests::reset();
		Services.reset();
	}
}

TEST_CASE("Check Transition Report", "[service][st12]") {
	SECTION("By default, the check that records a transition reports it") {
		auto& limitCheck = initialiseSingleLimitCheck();
		const auto aboveHighLimit = static_cast<uint32_t>(limitCheck.getHighLimit()) + 1;
		constexpr uint16_t numberOfNotifications = 1;
		setMonitoredValue(limitCheck, aboveHighLimit);

		onBoardMonitoringService.checkAll();

		REQUIRE(ServiceTests::count() == 1);
		Message report = ServiceTests::get(0);
		CHECK(report.serviceType == OnBoardMonitoringService::ServiceType);
		CHECK(report.messageType == OnBoardMonitoringService::CheckTransitionReport);
		CHECK(report.readUint16() == numberOfNotifications);
		checkLimitCheckNotification(report,
		                            {PMON::Unchecked, PMON::AboveHighLimit, TimeGetter::getCurrentTimeDefaultCUC(),
		                             static_cast<double>(aboveHighLimit)},
		                            limitCheck.getHighLimit());
		CHECK(limitCheck.getCheckTransitions().empty());

		onBoardMonitoringService.checkAll();
		CHECK(ServiceTests::count() == 1);

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("A transition is reported after the maximum transition reporting delay") {
		auto& limitCheck = initialiseSingleLimitCheck();
		constexpr uint16_t transitionReportingDelay = 2;
		onBoardMonitoringService.maximumTransitionReportingDelay = transitionReportingDelay;
		setMonitoredValue(limitCheck, static_cast<uint32_t>(limitCheck.getHighLimit()) + 1);

		onBoardMonitoringService.checkAll();
		for (uint16_t interval = 0; interval < transitionReportingDelay; interval++) {
			CHECK(ServiceTests::count() == 0);
			onBoardMonitoringService.checkAll();
		}

		REQUIRE(ServiceTests::count() == 1);
		CHECK(ServiceTests::get(0).messageType == OnBoardMonitoringService::CheckTransitionReport);
		CHECK(limitCheck.getCheckTransitions().empty());

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("The list is reported once it holds CheckTransitionListSize transitions") {
		auto& limitCheck = initialiseSingleLimitCheck();
		const auto withinLimits = static_cast<uint32_t>(limitCheck.getLowLimit());
		const auto aboveHighLimit = static_cast<uint32_t>(limitCheck.getHighLimit()) + 1;
		constexpr PMONLimit noLimitCrossed = 0;
		onBoardMonitoringService.maximumTransitionReportingDelay = LongestTransitionReportingDelay;

		for (uint8_t transition = 0; transition < CheckTransitionListSize; transition++) {
			CHECK(ServiceTests::count() == 0);
			setMonitoredValue(limitCheck, transition % 2 == 0 ? withinLimits : aboveHighLimit);
			onBoardMonitoringService.checkAll();
		}

		REQUIRE(ServiceTests::count() == 1);
		Message report = ServiceTests::get(0);
		CHECK(report.messageType == OnBoardMonitoringService::CheckTransitionReport);
		CHECK(report.readUint16() == CheckTransitionListSize);
		const Time::DefaultCUC checkTime = TimeGetter::getCurrentTimeDefaultCUC();
		PMON::CheckingStatus previousStatus = PMON::Unchecked;
		for (uint8_t transition = 0; transition < CheckTransitionListSize; transition++) {
			const bool isWithinLimits = transition % 2 == 0;
			const PMON::CheckingStatus currentStatus = isWithinLimits ? PMON::WithinLimits : PMON::AboveHighLimit;
			// Returning within the limits crosses the high limit again
			const PMONLimit limitCrossed = previousStatus == PMON::Unchecked ? noLimitCrossed : limitCheck.getHighLimit();
			checkLimitCheckNotification(report,
			                            {previousStatus, currentStatus, checkTime,
			                             static_cast<double>(isWithinLimits ? withinLimits : aboveHighLimit)},
			                            limitCrossed);
			previousStatus = currentStatus;
		}
		CHECK(limitCheck.getCheckTransitions().empty());

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("Checks never fill the check transition list, whatever runs them") {
		const bool checkThroughCheckAll = GENERATE(true, false);
		auto& limitCheck = initialiseSingleLimitCheck();
		const auto withinLimits = static_cast<uint32_t>(limitCheck.getLowLimit());
		const auto aboveHighLimit = static_cast<uint32_t>(limitCheck.getHighLimit()) + 1;
		constexpr size_t numberOfTransitions = 100;
		onBoardMonitoringService.maximumTransitionReportingDelay = LongestTransitionReportingDelay;

		for (size_t transition = 0; transition < numberOfTransitions; transition++) {
			const bool isAboveHighLimit = transition % 2 == 0;
			setMonitoredValue(limitCheck, isAboveHighLimit ? aboveHighLimit : withinLimits);
			if (checkThroughCheckAll) {
				onBoardMonitoringService.checkAll();
			} else {
				limitCheck.performCheck();
			}
			CHECK(limitCheck.getCheckingStatus() == (isAboveHighLimit ? PMON::AboveHighLimit : PMON::WithinLimits));
		}

		CHECK(ServiceTests::hasNoErrors());
		REQUIRE(ServiceTests::count() == numberOfTransitions / CheckTransitionListSize);
		for (uint64_t reportIndex = 0; reportIndex < ServiceTests::count(); reportIndex++) {
			Message& report = ServiceTests::get(reportIndex);
			CHECK(report.messageType == OnBoardMonitoringService::CheckTransitionReport);
			CHECK(report.readUint16() == CheckTransitionListSize);
		}

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("Adding a check that holds CheckTransitionListSize transitions reports them") {
		Fixtures::reset();
		auto& limitCheck = Fixtures::getInstance().monitoringDefinition2;
		limitCheck.setRepetitionNumber(SingleCheckRepetitionNumber);
		limitCheck.setBelowLowLimitEvent(PMON::NoEventDefinitionId);
		limitCheck.setAboveHighLimitEvent(PMON::NoEventDefinitionId);
		const auto withinLimits = static_cast<uint32_t>(limitCheck.getLowLimit());
		const auto aboveHighLimit = static_cast<uint32_t>(limitCheck.getHighLimit()) + 1;
		for (size_t transition = 0; transition < CheckTransitionListSize; transition++) {
			setMonitoredValue(limitCheck, transition % 2 == 0 ? aboveHighLimit : withinLimits);
			limitCheck.performCheck();
		}
		REQUIRE(limitCheck.getCheckTransitions().size() == CheckTransitionListSize);

		onBoardMonitoringService.addPMONLimitCheck(LimitCheckId, limitCheck);

		CHECK(ServiceTests::hasNoErrors());
		REQUIRE(ServiceTests::count() == 1);
		Message& report = ServiceTests::get(0);
		CHECK(report.messageType == OnBoardMonitoringService::CheckTransitionReport);
		CHECK(report.readUint16() == CheckTransitionListSize);
		CHECK(onBoardMonitoringService.getPMONDefinition(LimitCheckId).get().getCheckTransitions().empty());

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("The delay counts while the parameter monitoring function is disabled") {
		auto& limitCheck = initialiseSingleLimitCheck();
		constexpr uint16_t transitionReportingDelay = 1;
		onBoardMonitoringService.maximumTransitionReportingDelay = transitionReportingDelay;
		setMonitoredValue(limitCheck, static_cast<uint32_t>(limitCheck.getHighLimit()) + 1);

		onBoardMonitoringService.checkAll();
		disableParameterMonitoringFunction();
		CHECK(ServiceTests::count() == 0);
		onBoardMonitoringService.checkAll();

		REQUIRE(ServiceTests::count() == 1);
		CHECK(ServiceTests::get(0).messageType == OnBoardMonitoringService::CheckTransitionReport);

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("Deleting all definitions deletes their check transitions") {
		auto& limitCheck = initialiseSingleLimitCheck();
		constexpr uint16_t noTransitionReportingDelay = 0;
		constexpr uint16_t numberOfNotifications = 0;
		onBoardMonitoringService.maximumTransitionReportingDelay = LongestTransitionReportingDelay;
		setMonitoredValue(limitCheck, static_cast<uint32_t>(limitCheck.getHighLimit()) + 1);
		onBoardMonitoringService.checkAll();

		disableParameterMonitoringFunction();
		Message deleteAllRequest(OnBoardMonitoringService::ServiceType,
		                         OnBoardMonitoringService::DeleteAllParameterMonitoringDefinitions, Message::TC, 0);
		MessageParser::execute(deleteAllRequest);
		onBoardMonitoringService.maximumTransitionReportingDelay = noTransitionReportingDelay;
		onBoardMonitoringService.checkAll();
		requestOutOfLimitsReport();

		REQUIRE(ServiceTests::count() == 1);
		Message report = ServiceTests::get(0);
		CHECK(report.messageType == OnBoardMonitoringService::OutOfLimitsReport);
		CHECK(report.readUint16() == numberOfNotifications);

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("Deleting a definition reports its check transitions first") {
		auto& limitCheck = initialiseSingleLimitCheck();
		const auto aboveHighLimit = static_cast<uint32_t>(limitCheck.getHighLimit()) + 1;
		const PMONLimit highLimit = limitCheck.getHighLimit();
		constexpr uint16_t numberOfIds = 1;
		constexpr uint16_t numberOfNotifications = 1;
		constexpr uint16_t noDefinitions = 0;
		onBoardMonitoringService.maximumTransitionReportingDelay = LongestTransitionReportingDelay;
		setMonitoredValue(limitCheck, aboveHighLimit);
		onBoardMonitoringService.checkAll();
		limitCheck.setMonitoringEnabled(false);

		Message deleteRequest(OnBoardMonitoringService::ServiceType,
		                      OnBoardMonitoringService::DeleteParameterMonitoringDefinitions, Message::TC, 0);
		deleteRequest.appendUint16(numberOfIds);
		deleteRequest.append<PMONDefinitionId>(LimitCheckId);
		MessageParser::execute(deleteRequest);

		CHECK(onBoardMonitoringService.getCount(LimitCheckId) == noDefinitions);
		REQUIRE(ServiceTests::count() == 1);
		Message report = ServiceTests::get(0);
		CHECK(report.messageType == OnBoardMonitoringService::CheckTransitionReport);
		CHECK(report.readUint16() == numberOfNotifications);
		checkLimitCheckNotification(report,
		                            {PMON::Unchecked, PMON::AboveHighLimit, TimeGetter::getCurrentTimeDefaultCUC(),
		                             static_cast<double>(aboveHighLimit)},
		                            highLimit);

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("Modifying a definition reports its check transitions with the limit they crossed") {
		auto& limitCheck = initialiseSingleLimitCheck();
		const auto aboveHighLimit = static_cast<uint32_t>(limitCheck.getHighLimit()) + 1;
		const PMONLimit crossedHighLimit = limitCheck.getHighLimit();
		const PMONLimit modifiedHighLimit = crossedHighLimit + 1;
		constexpr uint16_t numberOfIds = 1;
		constexpr uint16_t numberOfNotifications = 1;
		onBoardMonitoringService.maximumTransitionReportingDelay = LongestTransitionReportingDelay;
		setMonitoredValue(limitCheck, aboveHighLimit);
		onBoardMonitoringService.checkAll();

		Message modifyRequest(OnBoardMonitoringService::ServiceType,
		                      OnBoardMonitoringService::ModifyParameterMonitoringDefinitions, Message::TC, 0);
		modifyRequest.appendUint16(numberOfIds);
		modifyRequest.append<PMONDefinitionId>(LimitCheckId);
		modifyRequest.append<ParameterId>(LimitCheckMonitoredParameterId);
		modifyRequest.append<PMONRepetitionNumber>(SingleCheckRepetitionNumber);
		modifyRequest.append<PMON::CheckType>(PMON::CheckType::Limit);
		modifyRequest.append<PMONLimit>(limitCheck.getLowLimit());
		modifyRequest.append<EventDefinitionId>(PMON::NoEventDefinitionId);
		modifyRequest.append<PMONLimit>(modifiedHighLimit);
		modifyRequest.append<EventDefinitionId>(PMON::NoEventDefinitionId);
		MessageParser::execute(modifyRequest);

		CHECK(limitCheck.getHighLimit() == modifiedHighLimit);
		REQUIRE(ServiceTests::count() == 1);
		Message report = ServiceTests::get(0);
		CHECK(report.messageType == OnBoardMonitoringService::CheckTransitionReport);
		CHECK(report.readUint16() == numberOfNotifications);
		checkLimitCheckNotification(report,
		                            {PMON::Unchecked, PMON::AboveHighLimit, TimeGetter::getCurrentTimeDefaultCUC(),
		                             static_cast<double>(aboveHighLimit)},
		                            crossedHighLimit);

		ServiceTests::reset();
		Services.reset();
	}
}

TEST_CASE("The expected value check reports the sample used for comparison", "[service][st12]") {
	constexpr uint64_t HighBit = uint64_t{1} << 53U;
	uint8_t reads = 0;
	auto getter = [&reads]() -> uint64_t {
		return HighBit + ++reads;
	};
	LazyParameter<uint64_t> parameter(getter);
	PMONExpectedValueCheck check(ExpectedValueCheckMonitoredParameterId, 1, 1, 1, PMON::NoEventDefinitionId);
	check.monitoredParameter = etl::ref<ParameterBase>(parameter);

	check.performCheck();

	CHECK(reads == 1);
	CHECK(check.getCheckingStatus() == PMON::ExpectedValue);
	REQUIRE(check.getCheckTransitions().size() == 1);
	CHECK(check.getCheckTransitions().front().value == static_cast<double>(HighBit + 1));
}

TEST_CASE("An ST[19] action removes a definition during an ST[12] check", "[service][st12][st19]") {
	initialiseParameterMonitoringDefinitions();
	onBoardMonitoringService.getPMONDefinition(ExpectedValueCheckId).get().setMonitoringEnabled(false);
	auto& limit = static_cast<PMONLimitCheck&>(onBoardMonitoringService.getPMONDefinition(LimitCheckId).get());
	limit.setMonitoringEnabled(true);
	limit.setRepetitionNumber(1);
	dynamic_cast<Parameter<uint32_t>&>(limit.monitoredParameter.get()).setValue(10);
	auto& delta = onBoardMonitoringService.getPMONDefinition(DeltaCheckId).get();
	delta.setMonitoringEnabled(true);

	Message remove(OnBoardMonitoringService::ServiceType, OnBoardMonitoringService::DeleteParameterMonitoringDefinitions,
	               Message::TC, ApplicationId);
	remove.appendUint16(1);
	remove.append<PMONDefinitionId>(ExpectedValueCheckId);
	Message add(EventActionService::ServiceType, EventActionService::AddEventAction, Message::TC, ApplicationId);
	add.append<NumberOfEventActionDefinitions>(1);
	add.append<ApplicationProcessId>(ApplicationId);
	add.append<EventDefinitionId>(limit.getAboveHighLimitEvent());
	add.appendString(MessageParser::compose(remove));
	MessageParser::execute(add);
	Message enable(EventActionService::ServiceType, EventActionService::EnableEventAction, Message::TC, ApplicationId);
	enable.append<NumberOfEventActionDefinitions>(0);
	MessageParser::execute(enable);

	onBoardMonitoringService.checkAll();

	CHECK(onBoardMonitoringService.getCount(ExpectedValueCheckId) == 0);
	CHECK(limit.getRepetitionCounter() == 1);
	CHECK(delta.getRepetitionCounter() == 1);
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

		// Establishing UnexpectedValue raises the configured event, with low severity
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

		// The below-low-limit event of the fixture is informative
		REQUIRE(ServiceTests::count() == 1);
		Message belowLowLimitReport = ServiceTests::get(0);
		CHECK(belowLowLimitReport.messageType == EventReportService::MessageType::InformativeEventReport);
		CHECK(belowLowLimitReport.read<EventDefinitionId>() == pmon.getBelowLowLimitEvent());

		param->setValue(15); // Above the high limit of 9
		for (int i = 0; i < TestCheckCount; i++) {
			pmon.performCheck();
		}
		CHECK(pmon.getCheckingStatus() == PMON::AboveHighLimit);

		// The above-high-limit event of the fixture has low severity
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

		// The above-high-threshold event of the fixture has high severity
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
		CHECK(pmon.getCheckTransitions()[0].previousStatus == PMON::Unchecked);
		CHECK(pmon.getCheckTransitions()[0].currentStatus == PMON::ExpectedValue);

		// Second transition: ExpectedValue -> UnexpectedValue
		param->setValue(5);
		for (int i = 0; i < TestCheckCount; i++) {
			pmon.performCheck();
		}
		// Check newest transition
		CHECK(pmon.getCheckTransitions()[1].previousStatus == PMON::ExpectedValue);
		CHECK(pmon.getCheckTransitions()[1].currentStatus == PMON::UnexpectedValue);
		// Check previous transition
		CHECK(pmon.getCheckTransitions()[0].previousStatus == PMON::Unchecked);
		CHECK(pmon.getCheckTransitions()[0].currentStatus == PMON::ExpectedValue);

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
		CHECK(pmon.getCheckTransitions()[0].previousStatus == PMON::Unchecked);
		CHECK(pmon.getCheckTransitions()[0].currentStatus == PMON::WithinLimits);

		// Second transition: WithinLimits -> BelowLowLimit
		param.setValue(1);
		for (int i = 0; i < TestCheckCount; i++) {
			pmon.performCheck();
		}
		// Check newest transition
		CHECK(pmon.getCheckTransitions()[1].previousStatus == PMON::WithinLimits);
		CHECK(pmon.getCheckTransitions()[1].currentStatus == PMON::BelowLowLimit);
		// Check previous transition
		CHECK(pmon.getCheckTransitions()[0].previousStatus == PMON::Unchecked);
		CHECK(pmon.getCheckTransitions()[0].currentStatus == PMON::WithinLimits);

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
		CHECK(pmon.getCheckTransitions()[0].previousStatus == PMON::Invalid);
		CHECK(pmon.getCheckTransitions()[0].currentStatus == PMON::WithinThreshold);

		// Second transition: WithinThreshold -> AboveHighThreshold
		prevValue = 0;
		UTCTimestamp mockTime = CheckMockTimes.back();
		for (int i = 0; i < TestCheckCount; i++) {
			mockTime += CheckInterval;
			ServiceTests::setMockTime(mockTime);
			prevValue += 180;
			param.setValue(prevValue);
			pmon.performCheck();
		}
		// Check newest transition
		CHECK(pmon.getCheckTransitions()[1].previousStatus == PMON::WithinThreshold);
		CHECK(pmon.getCheckTransitions()[1].currentStatus == PMON::AboveHighThreshold);
		// Check previous transition
		CHECK(pmon.getCheckTransitions()[0].previousStatus == PMON::Invalid);
		CHECK(pmon.getCheckTransitions()[0].currentStatus == PMON::WithinThreshold);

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

		for (size_t transition = 0; transition < numberOfTransitions; transition++) {
			const bool aboveHighLimit = transition % 2 == 0;
			param->setValue(aboveHighLimit ? highLimit + 1 : lowLimit);
			pmon.performCheck();
			CHECK(pmon.getCheckingStatus() == (aboveHighLimit ? PMON::AboveHighLimit : PMON::WithinLimits));
		}

		CHECK(pmon.getCheckTransitions().size() == CheckTransitionListSize);
		CHECK(static_cast<size_t>(ServiceTests::countThrownErrors(ErrorHandler::PMONCheckTransitionsFull)) ==
		      numberOfTransitions - CheckTransitionListSize);
		CHECK(ServiceTests::count() == numberOfTransitions / 2);

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("A transition holds the value of its last check and the time of the first check of its run") {
		initialiseParameterMonitoringDefinitions();
		auto& pmon = Fixtures::getInstance().monitoringDefinition2;

		constexpr PMONRepetitionNumber repetitionNumber = 3;
		constexpr size_t numberOfTransitions = 1;
		pmon.setRepetitionNumber(repetitionNumber);
		const auto withinLimits = static_cast<uint32_t>(pmon.getLowLimit());
		const auto aboveHighLimit = static_cast<uint32_t>(pmon.getHighLimit()) + 1;
		const uint32_t furtherAboveHighLimit = aboveHighLimit + 1;

		// The check within the limits starts a new run of checks
		checkAt(pmon, CheckMockTimes[0], aboveHighLimit);
		checkAt(pmon, CheckMockTimes[1], withinLimits);
		checkAt(pmon, CheckMockTimes[2], aboveHighLimit);
		checkAt(pmon, CheckMockTimes[3], aboveHighLimit);
		checkAt(pmon, CheckMockTimes[4], furtherAboveHighLimit);

		REQUIRE(pmon.getCheckTransitions().size() == numberOfTransitions);
		const auto& transition = pmon.getCheckTransitions().front();
		CHECK(transition.previousStatus == PMON::Unchecked);
		CHECK(transition.currentStatus == PMON::AboveHighLimit);
		CHECK(transition.value == furtherAboveHighLimit);
		CHECK(transition.time == Time::DefaultCUC(CheckMockTimes[2]));

		ServiceTests::reset();
		Services.reset();
	}
}

