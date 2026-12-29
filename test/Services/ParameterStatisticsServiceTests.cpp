#include <iostream>
#include <map>
#include "ECSS_Definitions.hpp"
#include "Message.hpp"
#include "Parameters/PlatformParameters.hpp"
#include "ServiceTests.hpp"
#include "catch2/catch_all.hpp"
#include "etl/limits.h"

/**
 * System-statistics initialization, so there are actual statistics in the map to work with.
 */
void initializeStatistics(uint16_t interval1, uint16_t interval2) {
	Statistic stat1;
	Statistic stat2;
	stat1.selfSamplingInterval = interval1;
	stat2.selfSamplingInterval = interval2;
	ParameterId id1 = 7;
	ParameterId id2 = 5;

	int numOfSamples = 3;
	for (int i = 0; i < numOfSamples; i++) { // Values of stat-1: [ 1, 3, 5 ]
		stat1.updateStatistics(i * 2 + 1);
	}
	numOfSamples = 6;
	for (int i = 0; i < numOfSamples; i++) { // Values of stat-2: [ 3, 5, 7, 9, 11, 13 ]
		stat2.updateStatistics(i * 2 + 3);
	}
	Services.parameterStatistics.statisticsMap.insert({id1, stat1});
	Services.parameterStatistics.statisticsMap.insert({id2, stat2});
}

static void requestStatisticsDefinition(ParameterId parameterId, SamplingInterval samplingInterval) {
	Message request =
	    Message(ParameterStatisticsService::ServiceType,
	            ParameterStatisticsService::MessageType::AddOrUpdateParameterStatisticsDefinitions, Message::TC, 1);
	constexpr uint16_t NumOfIds = 1;
	request.appendUint16(NumOfIds);
	request.append<ParameterId>(parameterId);
	request.append<SamplingInterval>(samplingInterval);
	MessageParser::execute(request);
}

static void requestPeriodicReporting(SamplingInterval reportingInterval) {
	Message request =
	    Message(ParameterStatisticsService::ServiceType,
	            ParameterStatisticsService::MessageType::EnablePeriodicParameterReporting, Message::TC, 1);
	request.append<SamplingInterval>(reportingInterval);
	MessageParser::execute(request);
}

static void addStatisticsDefinition(ParameterId parameterId, SamplingInterval samplingInterval) {
	Statistic statistic;
	statistic.setSelfSamplingInterval(samplingInterval);
	REQUIRE(Services.parameterStatistics.statisticsMap.insert({parameterId, statistic}).second);
}

static void evaluateStatisticsUntil(uint32_t endMs) {
	uint32_t delayMs = 0;
	for (uint32_t timeMs = 0; timeMs <= endMs; timeMs += delayMs) {
		delayMs = Services.parameterStatistics.evaluateStatistics(delayMs);
		REQUIRE(delayMs > 0);
	}
}

static std::map<ParameterId, ParameterSampleCount> readSampleCounts(Message report) {
	constexpr uint16_t TimeSize = 4;
	constexpr uint16_t ValuesSize = 4 * sizeof(float) + 2 * TimeSize;
	std::map<ParameterId, ParameterSampleCount> sampleCounts;

	report.skipBytes(2 * TimeSize);
	const uint16_t numOfParameters = report.readUint16();
	for (uint16_t i = 0; i < numOfParameters; i++) {
		const ParameterId parameterId = report.read<ParameterId>();
		REQUIRE(sampleCounts.insert({parameterId, report.read<ParameterSampleCount>()}).second);
		report.skipBytes(ValuesSize);
	}
	return sampleCounts;
}

TEST_CASE("Reporting of statistics") {

	if (not Services.parameterStatistics.HasAutomaticStatisticsReset) {
		SECTION("Report statistics, with auto statistic reset disabled with TC") {
			initializeStatistics(6, 7);
			Message request = Message(ParameterStatisticsService::ServiceType,
			                          ParameterStatisticsService::MessageType::ReportParameterStatistics, Message::TC, 1);

			MessageParser::execute(request);
			CHECK(ServiceTests::count() == 1);

			Message report = ServiceTests::get(0);
			CHECK(report.serviceType == ParameterStatisticsService::ServiceType);
			CHECK(report.messageType == ParameterStatisticsService::MessageType::ParameterStatisticsReport);
			CHECK(report.read<Time::DefaultCUC>().formatAsBytes() == 86769000); // start time
			CHECK(report.read<Time::DefaultCUC>().formatAsBytes() == 86769000); // end time
			CHECK(report.readUint16() == 2);                                    // number of parameters reported
			// Parameter B
			CHECK(report.read<ParameterId>() == 5);                             // ID-2
			CHECK(report.read<ParameterSampleCount>() == 6);                    // number of samples
			CHECK(report.readFloat() == 13);                                    // max value
			CHECK(report.read<Time::DefaultCUC>().formatAsBytes() == 86769000); // max time
			CHECK(report.readFloat() == 3);                                     // min value
			CHECK(report.read<Time::DefaultCUC>().formatAsBytes() == 86769000); // min time
			CHECK(report.readFloat() == 8);                                     // mean
			CHECK(report.readFloat() == Catch::Approx(3.41565).epsilon(0.01));
			// Parameter A
			CHECK(report.read<ParameterId>() == 7);                             // ID-1
			CHECK(report.read<ParameterSampleCount>() == 3);                    // number of samples
			CHECK(report.readFloat() == 5);                                     // max value
			CHECK(report.read<Time::DefaultCUC>().formatAsBytes() == 86769000); // max time
			CHECK(report.readFloat() == 1);                                     // min value
			CHECK(report.read<Time::DefaultCUC>().formatAsBytes() == 86769000); // min time
			CHECK(report.readFloat() == 3);                                     // mean
			CHECK(static_cast<int>(report.readFloat()) == 1);                   // stddev

			CHECK(not Services.parameterStatistics.statisticsMap[5].statisticsAreInitialized());
			CHECK(not Services.parameterStatistics.statisticsMap[7].statisticsAreInitialized());
		}

		SECTION("Report statistics, with auto statistics reset disabled, but reset is given by TC") {
			Message request = Message(ParameterStatisticsService::ServiceType,
			                          ParameterStatisticsService::MessageType::ReportParameterStatistics, Message::TC, 1);
			request.appendBoolean(true);
			Services.parameterStatistics.statisticsMap[5].mean = 5;
			Services.parameterStatistics.statisticsMap[7].mean = 3;

			CHECK(not Services.parameterStatistics.statisticsMap[5].statisticsAreInitialized());
			CHECK(not Services.parameterStatistics.statisticsMap[7].statisticsAreInitialized());

			MessageParser::execute(request);

			CHECK(Services.parameterStatistics.statisticsMap[5].statisticsAreInitialized());
			CHECK(Services.parameterStatistics.statisticsMap[7].statisticsAreInitialized());
		}

		ServiceTests::reset();

		SECTION("Report statistics, with auto statistic reset disabled without TC") {
			initializeStatistics(6, 7);
			Services.parameterStatistics.reportParameterStatistics(false);

			CHECK(ServiceTests::count() == 1);

			Message report = ServiceTests::get(0);
			CHECK(report.serviceType == ParameterStatisticsService::ServiceType);
			CHECK(report.messageType == ParameterStatisticsService::MessageType::ParameterStatisticsReport);
			CHECK(report.read<Time::DefaultCUC>().formatAsBytes() == 86769000); // start time
			CHECK(report.read<Time::DefaultCUC>().formatAsBytes() == 86769000); // end time
			CHECK(report.readUint16() == 2);                                    // number of parameters reported
			// Parameter B
			CHECK(report.read<ParameterId>() == 5);                             // ID-2
			CHECK(report.read<ParameterSampleCount>() == 6);                    // number of samples
			CHECK(report.readFloat() == 13);                                    // max value
			CHECK(report.read<Time::DefaultCUC>().formatAsBytes() == 86769000); // max time
			CHECK(report.readFloat() == 3);                                     // min value
			CHECK(report.read<Time::DefaultCUC>().formatAsBytes() == 86769000); // min time
			CHECK(report.readFloat() == 8);                                     // mean
			CHECK(report.readFloat() == Catch::Approx(3.41565).epsilon(0.01));
			// Parameter A
			CHECK(report.read<ParameterId>() == 7);                             // ID-1
			CHECK(report.read<ParameterSampleCount>() == 3);                    // number of samples
			CHECK(report.readFloat() == 5);                                     // max value
			CHECK(report.read<Time::DefaultCUC>().formatAsBytes() == 86769000); // max time
			CHECK(report.readFloat() == 1);                                     // min value
			CHECK(report.read<Time::DefaultCUC>().formatAsBytes() == 86769000); // min time
			CHECK(report.readFloat() == 3);                                     // mean
			CHECK(static_cast<int>(report.readFloat()) == 1);                   // stddev

			CHECK(not Services.parameterStatistics.statisticsMap[5].statisticsAreInitialized());
			CHECK(not Services.parameterStatistics.statisticsMap[7].statisticsAreInitialized());
		}

		SECTION("Report statistics, with auto statistics reset disabled, but reset is given with args, without TC") {
			Services.parameterStatistics.statisticsMap[5].mean = 5;
			Services.parameterStatistics.statisticsMap[7].mean = 3;

			CHECK(not Services.parameterStatistics.statisticsMap[5].statisticsAreInitialized());
			CHECK(not Services.parameterStatistics.statisticsMap[7].statisticsAreInitialized());

			Services.parameterStatistics.reportParameterStatistics(true);

			CHECK(Services.parameterStatistics.statisticsMap[5].statisticsAreInitialized());
			CHECK(Services.parameterStatistics.statisticsMap[7].statisticsAreInitialized());
		}
	}
	else {
		SECTION("Report statistics, with auto statistics reset enabled with TC") {
			Message request = Message(ParameterStatisticsService::ServiceType,
			                          ParameterStatisticsService::MessageType::ReportParameterStatistics, Message::TC, 1);
			MessageParser::execute(request);

			CHECK(Services.parameterStatistics.statisticsMap[5].statisticsAreInitialized());
			CHECK(Services.parameterStatistics.statisticsMap[7].statisticsAreInitialized());
		}

		ServiceTests::reset();

		SECTION("Report statistics, with auto statistics reset enabled without TC") {
			Services.parameterStatistics.reportParameterStatistics(false);

			CHECK(Services.parameterStatistics.statisticsMap[5].statisticsAreInitialized());
			CHECK(Services.parameterStatistics.statisticsMap[7].statisticsAreInitialized());
		}
	}
}

TEST_CASE("Resetting the parameter statistics") {
	SECTION("Reset via TC") {
		initializeStatistics(6, 7);
		Message request = Message(ParameterStatisticsService::ServiceType,
		                          ParameterStatisticsService::MessageType::ResetParameterStatistics, Message::TC, 1);

		CHECK(not Services.parameterStatistics.statisticsMap[5].statisticsAreInitialized());
		CHECK(not Services.parameterStatistics.statisticsMap[7].statisticsAreInitialized());

		MessageParser::execute(request);

		CHECK(Services.parameterStatistics.statisticsMap[5].statisticsAreInitialized());
		CHECK(Services.parameterStatistics.statisticsMap[7].statisticsAreInitialized());

		ServiceTests::reset();
	}

	SECTION("Reset without TC") {
		initializeStatistics(6, 7);

		CHECK(not Services.parameterStatistics.statisticsMap[5].statisticsAreInitialized());
		CHECK(not Services.parameterStatistics.statisticsMap[7].statisticsAreInitialized());

		Services.parameterStatistics.resetParameterStatistics();

		CHECK(Services.parameterStatistics.statisticsMap[5].statisticsAreInitialized());
		CHECK(Services.parameterStatistics.statisticsMap[7].statisticsAreInitialized());

		ServiceTests::reset();
	}
}

TEST_CASE("Enable the periodic reporting of statistics") {
	SECTION("Valid reporting interval requested") {
		initializeStatistics(6, 7);
		Message request =
		    Message(ParameterStatisticsService::ServiceType,
		            ParameterStatisticsService::MessageType::EnablePeriodicParameterReporting, Message::TC, 1);
		request.append<SamplingInterval>(7);
		Services.parameterStatistics.setPeriodicReportingStatus(false);
		CHECK(Services.parameterStatistics.getReportingIntervalMs() == 700);

		MessageParser::execute(request);
		CHECK(ServiceTests::count() == 0);

		CHECK(Services.parameterStatistics.getPeriodicReportingStatus() == true);
		CHECK(Services.parameterStatistics.getReportingIntervalMs() == 7);
	}

	SECTION("Invalid reporting interval requested") {
		Message request2 =
		    Message(ParameterStatisticsService::ServiceType,
		            ParameterStatisticsService::MessageType::EnablePeriodicParameterReporting, Message::TC, 1);
		request2.append<SamplingInterval>(3);
		Services.parameterStatistics.setPeriodicReportingStatus(false);
		CHECK(Services.parameterStatistics.getReportingIntervalMs() == 7);

		MessageParser::execute(request2);
		CHECK(ServiceTests::count() == 1);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::InvalidSamplingRateError) == 1);
		CHECK(Services.parameterStatistics.getPeriodicReportingStatus() == false);
		CHECK(Services.parameterStatistics.getReportingIntervalMs() == 7);

		ServiceTests::reset();
	}

	SECTION("Reject a reporting interval shorter than a sampling interval") {
		addStatisticsDefinition(0, 100);
		addStatisticsDefinition(1, 300);
		Services.parameterStatistics.setPeriodicReportingStatus(false);

		requestPeriodicReporting(299);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::InvalidSamplingRateError) == 1);
		CHECK(Services.parameterStatistics.getPeriodicReportingStatus() == false);
		CHECK(Services.parameterStatistics.getReportingIntervalMs() == 700);

		requestPeriodicReporting(300);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::InvalidSamplingRateError) == 1);
		CHECK(Services.parameterStatistics.getPeriodicReportingStatus() == true);
		CHECK(Services.parameterStatistics.getReportingIntervalMs() == 300);

		ServiceTests::reset();
	}

	SECTION("Reject a reporting interval below the shortest one") {
		requestPeriodicReporting(4);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::InvalidSamplingRateError) == 1);
		CHECK(Services.parameterStatistics.getReportingIntervalMs() == 700);

		requestPeriodicReporting(5);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::InvalidSamplingRateError) == 1);
		CHECK(Services.parameterStatistics.getReportingIntervalMs() == 5);

		ServiceTests::reset();
	}
}

TEST_CASE("Disabling the periodic reporting of statistics") {
	Message request =
	    Message(ParameterStatisticsService::ServiceType,
	            ParameterStatisticsService::MessageType::DisablePeriodicParameterReporting, Message::TC, 1);

	SECTION("Successfully disable the periodic reporting") {
		initializeStatistics(6, 7);
		Services.parameterStatistics.setPeriodicReportingStatus(true);

		MessageParser::execute(request);
		REQUIRE(Services.parameterStatistics.getPeriodicReportingStatus() == false);
		CHECK(Services.parameterStatistics.getReportingIntervalMs() == 700);

		ServiceTests::reset();
	}

	SECTION("The definition report has a zero reporting interval") {
		MessageParser::execute(request);
		Message reportRequest =
		    Message(ParameterStatisticsService::ServiceType,
		            ParameterStatisticsService::MessageType::ReportParameterStatisticsDefinitions, Message::TC, 1);
		MessageParser::execute(reportRequest);

		CHECK(ServiceTests::count() == 1);
		CHECK(ServiceTests::get(0).read<SamplingInterval>() == 0);

		ServiceTests::reset();
	}

	SECTION("New definitions are checked against the same reporting interval") {
		const SamplingInterval reportingIntervalMs = Services.parameterStatistics.getReportingIntervalMs();
		MessageParser::execute(request);

		requestStatisticsDefinition(0, reportingIntervalMs);
		CHECK(ServiceTests::hasNoErrors());
		CHECK(Services.parameterStatistics.statisticsMap[0].selfSamplingInterval == reportingIntervalMs);

		requestStatisticsDefinition(1, reportingIntervalMs + 1);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::InvalidSamplingRateError) == 1);
		CHECK(not Services.parameterStatistics.statisticsMap.contains(1));

		ServiceTests::reset();
	}
}

TEST_CASE("Add/Update statistics definitions") {
	SECTION("Update existing parameter statistic definition") {
		initializeStatistics(75, 240);
		Statistic newStatistic;
		newStatistic.setSelfSamplingInterval(0);
		Services.parameterStatistics.statisticsMap.insert({0, newStatistic});

		Message request =
		    Message(ParameterStatisticsService::ServiceType,
		            ParameterStatisticsService::MessageType::AddOrUpdateParameterStatisticsDefinitions, Message::TC, 1);
		ParameterId numOfIds = 1;
		request.appendUint16(numOfIds);

		ParameterId paramId1 = 0;
		SamplingInterval interval1 = 140;
		request.append<ParameterId>(paramId1);
		request.append<SamplingInterval>(interval1);

		CHECK(Services.parameterStatistics.statisticsMap.size() == 3);

		MessageParser::execute(request);

		REQUIRE(ServiceTests::count() == 0);
		CHECK(Services.parameterStatistics.statisticsMap.size() == 3);
		CHECK(Services.parameterStatistics.statisticsMap[0].selfSamplingInterval == 140);

		ServiceTests::reset();
	}

	SECTION("Add new statistic definition") {
		initializeStatistics(7, 6);
		Message request =
		    Message(ParameterStatisticsService::ServiceType,
		            ParameterStatisticsService::MessageType::AddOrUpdateParameterStatisticsDefinitions, Message::TC, 1);
		ParameterId numOfIds = 1;
		request.appendUint16(numOfIds);

		ParameterId paramId1 = 1;
		SamplingInterval interval1 = 320;
		request.append<ParameterId>(paramId1);
		request.append<SamplingInterval>(interval1);

		CHECK(Services.parameterStatistics.statisticsMap.size() == 2);

		MessageParser::execute(request);

		REQUIRE(ServiceTests::count() == 0);
		CHECK(Services.parameterStatistics.statisticsMap.size() == 3);
		CHECK(Services.parameterStatistics.statisticsMap[1].selfSamplingInterval == 320);

		ServiceTests::reset();
	}

	SECTION("Accept a sampling interval below or equal to the reporting interval") {
		const SamplingInterval reportingIntervalMs = Services.parameterStatistics.getReportingIntervalMs();
		requestStatisticsDefinition(0, reportingIntervalMs - 1);
		requestStatisticsDefinition(1, reportingIntervalMs);

		CHECK(ServiceTests::hasNoErrors());
		CHECK(Services.parameterStatistics.statisticsMap[0].selfSamplingInterval == reportingIntervalMs - 1);
		CHECK(Services.parameterStatistics.statisticsMap[1].selfSamplingInterval == reportingIntervalMs);

		ServiceTests::reset();
	}

	SECTION("Reject a sampling interval just above the reporting interval") {
		requestStatisticsDefinition(0, Services.parameterStatistics.getReportingIntervalMs() + 1);

		CHECK(ServiceTests::countThrownErrors(ErrorHandler::InvalidSamplingRateError) == 1);
		CHECK(Services.parameterStatistics.statisticsMap.empty());

		ServiceTests::reset();
	}

	SECTION("Reject a sampling interval below the shortest one") {
		requestStatisticsDefinition(0, 4);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::InvalidSamplingRateError) == 1);
		CHECK(Services.parameterStatistics.statisticsMap.empty());

		requestStatisticsDefinition(0, 5);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::InvalidSamplingRateError) == 1);
		CHECK(Services.parameterStatistics.statisticsMap[0].selfSamplingInterval == 5);

		ServiceTests::reset();
	}

	SECTION("All possible invalid requests combined with add/update") {
		initializeStatistics(70, 60);
		Statistic newStatistic;
		newStatistic.setSelfSamplingInterval(0);
		Services.parameterStatistics.statisticsMap.insert({0, newStatistic});

		Message request =
		    Message(ParameterStatisticsService::ServiceType,
		            ParameterStatisticsService::MessageType::AddOrUpdateParameterStatisticsDefinitions, Message::TC, 1);
		ParameterId numOfIds = 6;
		request.appendUint16(numOfIds);

		ParameterId paramId1 = 0;
		ParameterId paramId2 = 1;
		ParameterId paramId3 = 2;
		ParameterId paramId4 = ECSSParameterCount + 24;
		ParameterId paramId5 = ECSSParameterCount + 1;
		ParameterId paramId6 = 3;

		SamplingInterval interval1 = 140;
		SamplingInterval interval2 = 320;
		SamplingInterval interval3 = 2000;
		SamplingInterval interval4 = 70;
		SamplingInterval interval5 = 80;
		SamplingInterval interval6 = 90;

		request.append<ParameterId>(paramId1);
		request.append<SamplingInterval>(interval1);
		request.append<ParameterId>(paramId2);
		request.append<SamplingInterval>(interval2);
		request.append<ParameterId>(paramId3);
		request.append<SamplingInterval>(interval3);
		request.append<ParameterId>(paramId4);
		request.append<SamplingInterval>(interval4);
		request.append<ParameterId>(paramId5);
		request.append<SamplingInterval>(interval5);
		request.append<ParameterId>(paramId6);
		request.append<SamplingInterval>(interval6);

		CHECK(Services.parameterStatistics.statisticsMap.size() == 3);

		MessageParser::execute(request);

		REQUIRE(ServiceTests::count() == 4);
		CHECK(Services.parameterStatistics.statisticsMap.size() == 4);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::InvalidSamplingRateError) == 1);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::SetNonExistingParameter) == 2);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::MaxStatisticDefinitionsReached) == 1);
		CHECK(Services.parameterStatistics.statisticsMap[0].selfSamplingInterval == 140);
		CHECK(Services.parameterStatistics.statisticsMap[1].selfSamplingInterval == 320);

		ServiceTests::reset();
	}
}

TEST_CASE("Delete statistics definitions") {
	SECTION("Delete specified definitions") {
		Statistic stat1;
		Statistic stat2;
		Statistic stat3;
		Services.parameterStatistics.statisticsMap.insert({0, stat1});
		Services.parameterStatistics.statisticsMap.insert({1, stat2});
		Services.parameterStatistics.statisticsMap.insert({2, stat3});

		REQUIRE(Services.parameterStatistics.statisticsMap.size() == 3);
		REQUIRE(Services.parameterStatistics.statisticsMap.find(0) != Services.parameterStatistics.statisticsMap.end());
		REQUIRE(Services.parameterStatistics.statisticsMap.find(1) != Services.parameterStatistics.statisticsMap.end());
		REQUIRE(Services.parameterStatistics.statisticsMap.find(2) != Services.parameterStatistics.statisticsMap.end());

		Message request =
		    Message(ParameterStatisticsService::ServiceType,
		            ParameterStatisticsService::MessageType::DeleteParameterStatisticsDefinitions, Message::TC, 1);
		ParameterId numIds = 2;
		ParameterId id1 = 0;
		ParameterId id2 = 255; // Invalid ID
		request.appendUint16(numIds);
		request.append<ParameterId>(id1);
		request.append<ParameterId>(id2);

		Services.parameterStatistics.setPeriodicReportingStatus(true);
		MessageParser::execute(request);

		CHECK(Services.parameterStatistics.getPeriodicReportingStatus() == true);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::GetNonExistingParameter) == 1);
		CHECK(Services.parameterStatistics.statisticsMap.size() == 2);
	}

	SECTION("Delete all definitions") {
		Message request =
		    Message(ParameterStatisticsService::ServiceType,
		            ParameterStatisticsService::MessageType::DeleteParameterStatisticsDefinitions, Message::TC, 1);
		ParameterId numIds = 0;
		request.appendUint16(numIds);

		MessageParser::execute(request);

		CHECK(Services.parameterStatistics.getPeriodicReportingStatus() == false);
		CHECK(Services.parameterStatistics.statisticsMap.empty());

		ServiceTests::reset();
	}
}

TEST_CASE("Parameter statistics definition report") {
	SECTION("Check if the stored report is valid") {
		initializeStatistics(0, 12);
		REQUIRE(Services.parameterStatistics.statisticsMap.size() == 2);
		REQUIRE(Services.parameterStatistics.statisticsMap.find(7) != Services.parameterStatistics.statisticsMap.end());
		REQUIRE(Services.parameterStatistics.statisticsMap.find(5) != Services.parameterStatistics.statisticsMap.end());

		Message request =
		    Message(ParameterStatisticsService::ServiceType,
		            ParameterStatisticsService::MessageType::ReportParameterStatisticsDefinitions, Message::TC, 1);

		MessageParser::execute(request);

		CHECK(ServiceTests::count() == 1);
		Message report = ServiceTests::get(0);
		CHECK(report.read<SamplingInterval>() == 700); // Reporting interval
		CHECK(report.readUint16() == 2);               // Num of valid Ids
		CHECK(report.read<ParameterId>() == 5);        // Valid parameter ID
		CHECK(report.read<SamplingInterval>() == 12);  // Sampling interval
		CHECK(report.read<ParameterId>() == 7);
		CHECK(report.read<SamplingInterval>() == 0);

		ServiceTests::reset();
	}
}

TEST_CASE("Evaluation of statistics") {
	ServiceTests::reset();
	auto& parameterStatistics = Services.parameterStatistics;
	auto& statisticsMap = parameterStatistics.statisticsMap;
	const auto initialValue = PlatformParameters::parameter1.getValue();

	SECTION("Every definition has its own interval across periodic reports") {
		addStatisticsDefinition(0, 100);
		addStatisticsDefinition(1, 300);

		evaluateStatisticsUntil(2100);

		REQUIRE(ServiceTests::count() == 3);
		CHECK(readSampleCounts(ServiceTests::get(0)) == std::map<ParameterId, ParameterSampleCount>{{0, 7}, {1, 2}});
		CHECK(readSampleCounts(ServiceTests::get(1)) == std::map<ParameterId, ParameterSampleCount>{{0, 7}, {1, 2}});
		CHECK(readSampleCounts(ServiceTests::get(2)) == std::map<ParameterId, ParameterSampleCount>{{0, 7}, {1, 3}});
	}

	SECTION("A periodic report covers only its own interval") {
		addStatisticsDefinition(0, 100);
		requestPeriodicReporting(300);

		PlatformParameters::parameter1.setValue(10);
		parameterStatistics.evaluateStatistics(100);
		PlatformParameters::parameter1.setValue(20);
		parameterStatistics.evaluateStatistics(100);
		CHECK(ServiceTests::count() == 0);
		PlatformParameters::parameter1.setValue(30);
		parameterStatistics.evaluateStatistics(100);

		REQUIRE(ServiceTests::count() == 1);
		Message report = ServiceTests::get(0);
		report.read<Time::DefaultCUC>();
		report.read<Time::DefaultCUC>();
		CHECK(report.readUint16() == 1);
		CHECK(report.read<ParameterId>() == 0);
		CHECK(report.read<ParameterSampleCount>() == 3);
		CHECK(report.readFloat() == 30);
		report.read<Time::DefaultCUC>();
		CHECK(report.readFloat() == 10);
		report.read<Time::DefaultCUC>();
		CHECK(report.readFloat() == 20);

		PlatformParameters::parameter1.setValue(40);
		parameterStatistics.evaluateStatistics(100);
		CHECK(statisticsMap[0].sampleCounter == 1);
		CHECK(statisticsMap[0].min == 40);
	}

	SECTION("Sampling continues while periodic reporting is disabled") {
		addStatisticsDefinition(0, 100);
		parameterStatistics.setPeriodicReportingStatus(false);

		evaluateStatisticsUntil(1000);

		CHECK(ServiceTests::count() == 0);
		CHECK(statisticsMap[0].sampleCounter == 10);
	}

	SECTION("An early evaluation doesn't move the next sample") {
		addStatisticsDefinition(0, 100);

		CHECK(parameterStatistics.evaluateStatistics(100) == 100);
		CHECK(parameterStatistics.evaluateStatistics(40) == 60);
		CHECK(statisticsMap[0].sampleCounter == 1);
		CHECK(parameterStatistics.evaluateStatistics(60) == 100);
		CHECK(statisticsMap[0].sampleCounter == 2);
	}

	SECTION("A late evaluation skips the samples that it missed") {
		addStatisticsDefinition(0, 100);

		CHECK(parameterStatistics.evaluateStatistics(100) == 100);
		CHECK(parameterStatistics.evaluateStatistics(250) == 50);
		CHECK(statisticsMap[0].sampleCounter == 2);
		CHECK(parameterStatistics.evaluateStatistics(50) == 100);
		CHECK(statisticsMap[0].sampleCounter == 3);
	}

	SECTION("A late evaluation sends one report") {
		CHECK(parameterStatistics.evaluateStatistics(0) == 700);
		CHECK(parameterStatistics.evaluateStatistics(2000) == 100);
		CHECK(ServiceTests::count() == 1);
		CHECK(parameterStatistics.evaluateStatistics(100) == 700);
		CHECK(ServiceTests::count() == 2);
	}

	SECTION("TC[4,6] starts a new sampling interval") {
		parameterStatistics.setPeriodicReportingStatus(false);
		addStatisticsDefinition(0, 600);
		CHECK(parameterStatistics.evaluateStatistics(1100) == 100);

		requestStatisticsDefinition(1, 350);
		CHECK(parameterStatistics.evaluateStatistics(100) == 250);
		CHECK(statisticsMap[0].sampleCounter == 2);
		CHECK(statisticsMap[1].sampleCounter == 0);

		requestStatisticsDefinition(0, 200);
		CHECK(statisticsMap[0].sampleCounter == 0);
		CHECK(parameterStatistics.evaluateStatistics(200) == 50);
		CHECK(statisticsMap[0].sampleCounter == 1);
		CHECK(parameterStatistics.evaluateStatistics(50) == 150);
		CHECK(statisticsMap[1].sampleCounter == 1);
	}

	SECTION("TC[4,4] starts a new reporting interval") {
		CHECK(parameterStatistics.evaluateStatistics(600) == 100);

		requestPeriodicReporting(300);
		CHECK(parameterStatistics.evaluateStatistics(200) == 100);
		CHECK(ServiceTests::count() == 0);
		CHECK(parameterStatistics.evaluateStatistics(100) == 300);
		CHECK(ServiceTests::count() == 1);
	}

	SECTION("Enabling the periodic reports starts a new reporting interval") {
		CHECK(parameterStatistics.evaluateStatistics(0) == 700);
		CHECK(parameterStatistics.evaluateStatistics(600) == 100);
		parameterStatistics.setPeriodicReportingStatus(false);

		parameterStatistics.setPeriodicReportingStatus(true);
		CHECK(parameterStatistics.evaluateStatistics(600) == 100);
		CHECK(ServiceTests::count() == 0);
	}

	SECTION("A definition without a sampling interval uses the shortest one") {
		addStatisticsDefinition(0, 0);

		CHECK(parameterStatistics.evaluateStatistics(0) == 5);
		CHECK(parameterStatistics.evaluateStatistics(5) == 5);
		CHECK(statisticsMap[0].sampleCounter == 1);
	}

	SECTION("A definition of an unknown parameter reports an error at each sample") {
		addStatisticsDefinition(ECSSParameterCount + 1, 100);

		evaluateStatisticsUntil(700);

		CHECK(ServiceTests::countThrownErrors(ErrorHandler::InternalErrorType::NonExistentParameter) == 7);
		REQUIRE(ServiceTests::count() == 1);
		CHECK(readSampleCounts(ServiceTests::get(0)).empty());
	}

	SECTION("Without definitions and periodic reports the delay is the longest one") {
		parameterStatistics.setPeriodicReportingStatus(false);

		CHECK(parameterStatistics.evaluateStatistics(0) == etl::numeric_limits<SamplingInterval>::max());
	}

	SECTION("A report can count more than 65535 samples") {
		constexpr ParameterSampleCount NumOfSamples = 65536;
		addStatisticsDefinition(0, 100);
		for (uint32_t i = 0; i < NumOfSamples; i++) {
			statisticsMap[0].updateStatistics(i % 2 == 0 ? 1 : 3);
		}

		parameterStatistics.reportParameterStatistics(false);

		REQUIRE(ServiceTests::count() == 1);
		Message report = ServiceTests::get(0);
		CHECK(readSampleCounts(report) == std::map<ParameterId, ParameterSampleCount>{{0, NumOfSamples}});
		CHECK(statisticsMap[0].mean == Catch::Approx(2));
	}

	PlatformParameters::parameter1.setValue(initialValue);
	ServiceTests::reset();
}
