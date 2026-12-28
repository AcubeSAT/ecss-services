#include "ECSS_Configuration.hpp"
#ifdef SERVICE_PARAMETER
#include "ServicePool.hpp"
#include "Services/ParameterStatisticsService.hpp"
#include "etl/algorithm.h"
#include "etl/limits.h"

ParameterStatisticsService::ParameterStatisticsService() : evaluationStartTime(TimeGetter::getCurrentTimeDefaultCUC()) {
	initializeStatisticsMap();
	serviceType = ServiceType;
}

SamplingInterval ParameterStatisticsService::evaluateStatistics(uint32_t elapsedMs) {
	uint32_t nextDelayMs = etl::numeric_limits<SamplingInterval>::max();

	for (auto& [parameterId, statistic]: statisticsMap) {
		const uint32_t samplingIntervalMs = etl::max(statistic.selfSamplingInterval, MinimumSamplingIntervalMs);
		statistic.timeSinceSampleMs += elapsedMs;
		if (statistic.timeSinceSampleMs >= samplingIntervalMs) {
			statistic.timeSinceSampleMs %= samplingIntervalMs;
			if (auto parameter = Services.parameterManagement.getParameter(parameterId)) {
				statistic.updateStatistics(parameter->get().getValueAsDouble());
			} else {
				ErrorHandler::reportInternalError(ErrorHandler::InternalErrorType::NonExistentParameter);
			}
		}
		nextDelayMs = etl::min(nextDelayMs, samplingIntervalMs - statistic.timeSinceSampleMs);
	}

	if (periodicStatisticsReportingStatus) {
		timeSinceReportMs += elapsedMs;
		if (timeSinceReportMs >= reportingIntervalMs) {
			timeSinceReportMs %= reportingIntervalMs;
			reportParameterStatistics(true);
		}
		nextDelayMs = etl::min(nextDelayMs, reportingIntervalMs - timeSinceReportMs);
	}

	return static_cast<SamplingInterval>(nextDelayMs);
}

void ParameterStatisticsService::reportParameterStatistics(Message& request) {
	if (!request.assertTC(ServiceType, MessageType::ReportParameterStatistics)) {
		return;
	}
	parameterStatisticsReport();

	if (HasAutomaticStatisticsReset or request.readBoolean()) {
		resetParameterStatistics();
	}
}

void ParameterStatisticsService::reportParameterStatistics(bool reset) {
	parameterStatisticsReport();

	if (HasAutomaticStatisticsReset or reset) {
		resetParameterStatistics();
	}
}

void ParameterStatisticsService::parameterStatisticsReport() {
	Message report = createTM(ParameterStatisticsReport);
	report.append(evaluationStartTime);
	auto evaluationStopTime = TimeGetter::getCurrentTimeDefaultCUC();
	report.append(evaluationStopTime);

	uint16_t numOfValidParameters = 0; // NOLINT(misc-const-correctness)
	for (const auto& currentStatistic: statisticsMap) {
		const ParameterSampleCount numOfSamples = currentStatistic.second.sampleCounter;
		if (numOfSamples == 0) {
			continue;
		}
		numOfValidParameters++;
	}
	report.appendUint16(numOfValidParameters);

	for (auto& currentStatistic: statisticsMap) {
		const ParameterId currentId = currentStatistic.first;
		const ParameterSampleCount numOfSamples = currentStatistic.second.sampleCounter;
		if (numOfSamples == 0) {
			continue;
		}
		report.append<ParameterId>(currentId);
		report.append<ParameterSampleCount>(numOfSamples);
		currentStatistic.second.appendStatisticsToMessage(report);
	}
	handleMessage(report);
}

void ParameterStatisticsService::resetParameterStatistics(const Message& request) {
	if (!request.assertTC(ServiceType, MessageType::ResetParameterStatistics)) {
		return;
	}
	resetParameterStatistics();
}

void ParameterStatisticsService::resetParameterStatistics() {
	for (auto& it: statisticsMap) {
		it.second.resetStatistics();
	}
	evaluationStartTime = TimeGetter::getCurrentTimeDefaultCUC();
}

void ParameterStatisticsService::enablePeriodicStatisticsReporting(Message& request) {
	if (!request.assertTC(ServiceType, MessageType::EnablePeriodicParameterReporting)) {
		return;
	}

	const SamplingInterval timeInterval = request.readUint16();
	const auto isShorterThanSampling = [timeInterval](const auto& definition) {
		return timeInterval < definition.second.selfSamplingInterval;
	};

	if (timeInterval < MinimumSamplingIntervalMs or
	    etl::any_of(statisticsMap.begin(), statisticsMap.end(), isShorterThanSampling)) {
		ErrorHandler::reportError(request, ErrorHandler::ExecutionStartErrorType::InvalidSamplingRateError);
		return;
	}

	reportingIntervalMs = timeInterval;
	setPeriodicReportingStatus(true);
}

void ParameterStatisticsService::disablePeriodicStatisticsReporting(const Message& request) {
	if (!request.assertTC(ServiceType, MessageType::DisablePeriodicParameterReporting)) {
		return;
	}

	periodicStatisticsReportingStatus = false;
}

void ParameterStatisticsService::addOrUpdateStatisticsDefinitions(Message& request) {
	if (!request.assertTC(ServiceType, MessageType::AddOrUpdateParameterStatisticsDefinitions)) {
		return;
	}

	uint16_t const numOfIds = request.readUint16();
	for (uint16_t i = 0; i < numOfIds; i++) {
		const ParameterId currentId = request.read<ParameterId>();
		if (!Services.parameterManagement.parameterExists(currentId)) {
			ErrorHandler::reportError(request, ErrorHandler::ExecutionStartErrorType::SetNonExistingParameter);
			if (SupportsSamplingInterval) {
				request.skipBytes(sizeof(SamplingInterval));
			}
			continue;
		}
		bool const exists = statisticsMap.find(currentId) != statisticsMap.end(); // NOLINT(cppcoreguidelines-init-variables)
		SamplingInterval interval = 0;
		if (SupportsSamplingInterval) {
			interval = request.read<SamplingInterval>();
			if (interval < MinimumSamplingIntervalMs or interval > reportingIntervalMs) {
				ErrorHandler::reportError(request, ErrorHandler::ExecutionStartErrorType::InvalidSamplingRateError);
				continue;
			}
		}
		if (not exists) {
			if (statisticsMap.size() >= ECSSMaxStatisticParameters) {
				ErrorHandler::reportError(request,
				                          ErrorHandler::ExecutionStartErrorType::MaxStatisticDefinitionsReached);
				return;
			}
			Statistic newStatistic;
			if (SupportsSamplingInterval) {
				newStatistic.setSelfSamplingInterval(interval);
			}
			statisticsMap.insert({currentId, newStatistic});
		} else {
			if (SupportsSamplingInterval) {
				statisticsMap.at(currentId).setSelfSamplingInterval(interval);
			}
			statisticsMap.at(currentId).resetStatistics();
		}
	}
}

void ParameterStatisticsService::deleteStatisticsDefinitions(Message& request) {
	if (!request.assertTC(ServiceType, MessageType::DeleteParameterStatisticsDefinitions)) {
		return;
	}

	uint16_t const numOfIds = request.readUint16();
	if (numOfIds == 0) {
		statisticsMap.clear();
		periodicStatisticsReportingStatus = false;
		return;
	}
	for (uint16_t i = 0; i < numOfIds; i++) {
		const ParameterId currentId = request.read<ParameterId>();
		if (!Services.parameterManagement.parameterExists(currentId)) {
			ErrorHandler::reportError(request, ErrorHandler::GetNonExistingParameter);
			continue;
		}
		statisticsMap.erase(currentId);
	}
	if (statisticsMap.empty()) {
		periodicStatisticsReportingStatus = false;
	}
}

void ParameterStatisticsService::reportStatisticsDefinitions(const Message& request) {
	if (!request.assertTC(ServiceType, MessageType::ReportParameterStatisticsDefinitions)) {
		return;
	}
	statisticsDefinitionsReport();
}

void ParameterStatisticsService::statisticsDefinitionsReport() {
	Message definitionsReport = createTM(ParameterStatisticsDefinitionsReport);

	SamplingInterval currentReportingIntervalMs = 0;
	if (periodicStatisticsReportingStatus) {
		currentReportingIntervalMs = reportingIntervalMs;
	}
	definitionsReport.append<SamplingInterval>(currentReportingIntervalMs);
	definitionsReport.appendUint16(statisticsMap.size());

	for (const auto& currentParam: statisticsMap) {
		const ParameterId currentId = currentParam.first;
		const SamplingInterval samplingInterval = currentParam.second.selfSamplingInterval;
		definitionsReport.append<ParameterId>(currentId);
		if (SupportsSamplingInterval) {
			definitionsReport.append<SamplingInterval>(samplingInterval);
		}
	}
	handleMessage(definitionsReport);
}

void ParameterStatisticsService::execute(Message& message) {
	DefaultTimestamp currentTime;
	switch (message.messageType) {
		case ReportParameterStatistics:
			reportParameterStatistics(message);
			break;
		case ResetParameterStatistics:
			resetParameterStatistics(message);
			currentTime = getCurrentTime();
			break;
		case EnablePeriodicParameterReporting:
			currentTime = getCurrentTime();
			enablePeriodicStatisticsReporting(message);
			break;
		case DisablePeriodicParameterReporting:
			disablePeriodicStatisticsReporting(message);
			break;
		case AddOrUpdateParameterStatisticsDefinitions:
			addOrUpdateStatisticsDefinitions(message);
			break;
		case DeleteParameterStatisticsDefinitions:
			deleteStatisticsDefinitions(message);
			break;
		case ReportParameterStatisticsDefinitions:
			currentTime = getCurrentTime();
			reportStatisticsDefinitions(message);
			break;
		default:
			ErrorHandler::reportInternalError(ErrorHandler::OtherMessageType);
	}
}

ParameterStatisticsService::DefaultTimestamp ParameterStatisticsService::getCurrentTime() {
	return TimeGetter::getCurrentTimeDefaultCUC();
}

#endif
