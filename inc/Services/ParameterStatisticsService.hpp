#ifndef ECSS_SERVICES_PARAMETERSTATISTICSSERVICE_HPP
#define ECSS_SERVICES_PARAMETERSTATISTICSSERVICE_HPP

#include "ECSS_Definitions.hpp"
#include "ErrorHandler.hpp"
#include "Helpers/Statistic.hpp"
#include "Helpers/TimeGetter.hpp"
#include "Service.hpp"
#include "etl/deque.h"
#include "etl/flat_map.h"

/**
 * Implementation of the ST[04] parameter statistics reporting service, as defined in ECSS-E-ST-70-41C.
 *
 * @ingroup Services
 * @author Konstantinos Petridis <petridkon@gmail.com>
 */
class ParameterStatisticsService : public Service {
private:
	/**
	 * Interval of reporting in milliseconds
	 */
	static inline constexpr uint16_t InitialReportingIntervalMs = 700;
	/**
	 * The shortest sampling or reporting interval in milliseconds. Definitions that the platform adds without a sampling
	 * interval use it too.
	 */
	static inline constexpr SamplingInterval MinimumSamplingIntervalMs = 5;
	/**
	 * The time at which the evaluation of statistics is initialized. It is basically the time when the statistics
	 * are reset.
	 */
	Time::DefaultCUC evaluationStartTime;

	/**
	 * true means that the periodic statistics reporting is enabled
	 */
	bool periodicStatisticsReportingStatus = true;

	/**
	 * The parameter statistics reporting interval
	 */
	SamplingInterval reportingIntervalMs = InitialReportingIntervalMs;

	/**
	 * Time until the next periodic report in milliseconds
	 */
	SamplingInterval timeToNextReportMs = 0;

	/**
	 * If true, the next evaluation starts a new reporting interval. TCs set this flag instead of the countdown, because
	 * they can run in another task while evaluateStatistics() updates the countdown.
	 */
	bool isNewReportingInterval = true;

	/**
	 * Initializer of the statistics map, so that its content can be accessed by FreeRTOS tasks. The platform can also set
	 * reportingIntervalMs here.
	 */
	void initializeStatisticsMap();

	/**
	 * Advances the countdown of an activity that repeats on every interval. A late call skips the repetitions that it
	 * missed, without moving the ones that follow. The function reads the countdown only once, because a TC in another
	 * task can set it to zero at any time.
	 *
	 * @param elapsedMs The time since the previous call
	 * @param remainingMs The time until the next repetition, updated by this call. Zero makes the activity due and
	 * starts its first interval at this call.
	 * @param intervalMs The time between two repetitions. It can't be zero.
	 * @return True if the activity is due
	 */
	static bool advanceCountdown(uint32_t elapsedMs, SamplingInterval& remainingMs, SamplingInterval intervalMs);

public:
	inline static constexpr ServiceTypeNum ServiceType = 4;

	enum MessageType : uint8_t {
		ReportParameterStatistics = 1,
		ParameterStatisticsReport = 2,
		ResetParameterStatistics = 3,
		EnablePeriodicParameterReporting = 4,
		DisablePeriodicParameterReporting = 5,
		AddOrUpdateParameterStatisticsDefinitions = 6,
		DeleteParameterStatisticsDefinitions = 7,
		ReportParameterStatisticsDefinitions = 8,
		ParameterStatisticsDefinitionsReport = 9,
	};

	ParameterStatisticsService();

	/**
	 * Flat map containing parameters' IDs followed by the statistics that correspond to the specified parameter
	 */
	etl::flat_map<ParameterId, Statistic, ECSSMaxStatisticParameters> statisticsMap;

	/**
	 * If true, after every report reset the parameter statistics.
	 */
	const bool HasAutomaticStatisticsReset = false; // todo (#223): do const
	/**
	 * Indicates whether to append/read the sampling interval to/from message
	 */
	inline static constexpr bool SupportsSamplingInterval = true;

	/**
	 * Returns the periodic statistics reporting status
	 */
	inline bool getPeriodicReportingStatus() const {
		return periodicStatisticsReportingStatus;
	}

	/**
	 * Sets the value of the periodic statistics reporting status and starts a new reporting interval
	 */
	inline void setPeriodicReportingStatus(bool status) {
		isNewReportingInterval = true;
		periodicStatisticsReportingStatus = status;
	}

	/**
	 * Returns the periodic statistics reporting interval in milliseconds
	 */
	inline SamplingInterval getReportingIntervalMs() const {
		return reportingIntervalMs;
	}

	/**
	 * Samples the parameters that are due. If periodic reporting is enabled, it also sends a TM[4,2] at the end of each
	 * reporting interval and resets the statistics.
	 *
	 * Every definition has its own countdown, independent of the reporting interval. The platform calls this function
	 * again after the returned delay. It should call it sooner if a TC may have changed an interval in the meantime.
	 * Sampling continues while periodic reporting is disabled, because TC[4,1] can request the statistics at any time.
	 *
	 * @param elapsedMs The time since the previous call in milliseconds, or zero for the first call
	 * @return The time until the next sample or report in milliseconds
	 */
	SamplingInterval evaluateStatistics(uint32_t elapsedMs);

	/**
	 * TC[4,1] report the parameter statistics, by calling parameterStatisticsReport()
	 */
	void reportParameterStatistics(Message& request);

	/**
	 * Report the parameter statistics, by calling parameterStatisticsReport()
	 * This is **NOT** the function called by TC. It was created so that this function could be called
	 * from within a Platform (MCU, x86...) without needing to create a fake TC and pass through multiple functions.
	 *
	 * @param reset indicates whether each Statistic should be reset. Simulates the argument contained in the TC[4,1]
	 * that calls reportParameterStatistics(Message& request)
	 */
	void reportParameterStatistics(bool reset);

	/**
	 * Constructs and stores a TM[4,2] packet containing the parameter statistics report. It reports a copy of the
	 * statistics, because another task can change them in the meantime.
	 *
	 * @param reset indicates whether to reset each Statistic when the copy is complete. Samples taken while the packet
	 * is sent belong to the next report.
	 */
	void parameterStatisticsReport(bool reset);

	/**
	 * TC[4,3] reset parameter statistics, clearing all samples and values. This is the function called by TC from
	 * the GS.
	 */
	void resetParameterStatistics(const Message& request);

	/**
	 * This function clears all the samples.
	 */
	void resetParameterStatistics();

	/**
	 * TC[4,4] enable periodic parameter statistics reporting. As per 6.4.6.2d, the reporting interval can't be smaller
	 * than the sampling interval of any definition. The first report also contains the earlier samples since the last
	 * reset.
	 */
	void enablePeriodicStatisticsReporting(Message& request);

	/**
	 * TC[4,5] disable periodic parameter statistics reporting. The reporting interval stays the same, because TC[4,6]
	 * checks sampling intervals against it.
	 */
	void disablePeriodicStatisticsReporting(const Message& request);

	/**
	 * TC[4,6] add or update parameter statistics definitions
	 */
	void addOrUpdateStatisticsDefinitions(Message& request);

	/**
	 * TC[4,7] delete parameter statistics definitions.
	 */
	void deleteStatisticsDefinitions(Message& request);

	/**
	 * TC[4,8] report the parameter statistics definitions, by calling statisticsDefinitionsReport()
	 */
	void reportStatisticsDefinitions(const Message& request);
	/**
	 * Constructs and stores a TM[4,9] packet containing the parameter statistics definitions report.
	 */
	void statisticsDefinitionsReport();

	/**
	 * Calls the suitable function that executes a telecommand packet. The source of that packet
	 * is the ground station.
	 *
	 * @note This function is called from the main execute() that is defined in the file MessageParser.hpp
	 * @param message Contains the necessary parameters to call the suitable subservice
	 */
	void execute(Message& message);

	/**
	 * BaseBytes: 4 bytes, FractionBytes: 0 bytes, Num: 1, Denom: 10.
	 */
	using DefaultTimestamp = TimeStamp<4, 0, 1, 10>; // NOLINT(cppcoreguidelines-avoid-magic-numbers)

	/**
	 * Get the current time as a TimeStamp object.
	 */
	DefaultTimestamp getCurrentTime();
};

#endif
