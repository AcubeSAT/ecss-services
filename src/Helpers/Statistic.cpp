#include "Helpers/Statistic.hpp"
#include <cmath>

void Statistic::updateStatistics(double value) {
	if (not std::isfinite(value)) {
		return;
	}
	if (value > max) {
		max = value;
		timeOfMaxValue = TimeGetter::getCurrentTimeDefaultCUC();
	}
	if (value < min) {
		min = value;
		timeOfMinValue = TimeGetter::getCurrentTimeDefaultCUC();
	}
	if (sampleCounter + 1 > 0) {  //cppcheck-suppress knownConditionTrueFalse
		mean = (mean * sampleCounter + value) / (sampleCounter + 1);
	}
	sumOfSquares += pow(value, 2);
	sampleCounter++;
}

void Statistic::appendStatisticsToMessage(Message& report) const {
	report.appendFloat(static_cast<float>(max));
	report.append(timeOfMaxValue);
	report.appendFloat(static_cast<float>(min));
	report.append(timeOfMinValue);
	report.appendFloat(static_cast<float>(mean));

	if constexpr (SupportsStandardDeviation) {
		double standardDeviation = 0;
		if (sampleCounter == 0) {
			standardDeviation = 0;
		} else {
			const double meanOfSquares = sumOfSquares / sampleCounter;
			standardDeviation = sqrt(abs(meanOfSquares - pow(mean, 2))); // NOLINT(bugprone-narrowing-conversions,cppcoreguidelines-narrowing-conversions
		}
		report.appendFloat(static_cast<float>(standardDeviation));
	}
}

void Statistic::setSelfSamplingInterval(SamplingInterval samplingInterval) {
	this->selfSamplingInterval = samplingInterval;
	this->timeToNextSampleMs = 0;
}

void Statistic::resetStatistics() {
	max = -std::numeric_limits<double>::infinity();
	min = std::numeric_limits<double>::infinity();
	timeOfMaxValue = Time::DefaultCUC(0);
	timeOfMinValue = Time::DefaultCUC(0);
	mean = 0;
	sumOfSquares = 0;
	sampleCounter = 0;
}

bool Statistic::statisticsAreInitialized() const {
	return (sampleCounter == 0 and mean == 0 and sumOfSquares == 0 and
	        timeOfMaxValue == Time::DefaultCUC(0) and timeOfMinValue == Time::DefaultCUC(0) and
	        max == -std::numeric_limits<double>::infinity() and min == std::numeric_limits<double>::infinity());
}
