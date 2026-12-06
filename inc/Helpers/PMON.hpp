#pragma once
#include <cstdint>
#include <limits>
#include "ECSS_Definitions.hpp"
#include "Helpers/Parameter.hpp"
#include "Message.hpp"
#include "Service.hpp"
#include "TimeGetter.hpp"
#include "etl/functional.h"
#include "etl/optional.h"
#include "etl/span.h"
#include "etl/vector.h"

/**
 * Maximum number of check-status transitions stored per PMON definition.
 * It is also the maximum number of transitions required for issuing a check transition report (6.12.3.7c of
 * ECSS-E-ST-70-41C).
 * Defined here so firmware platforms do not need a matching ECSS_Definitions entry.
 */
inline constexpr uint8_t CheckTransitionListSize = 5;

/**
 * Base class for Parameter Monitoring definitions. Contains the common variables of all check types.
 */
class PMON {
public:
	/**
	 * The checking status of a parameter monitoring definition, as defined in ECSS-E-ST-70-41C 6.12.3.4d.
	 */
	enum CheckingStatus : uint8_t {
		Unchecked = 1,
		Invalid = 2,
		ExpectedValue = 3,
		UnexpectedValue = 4,
		WithinLimits = 5,
		BelowLowLimit = 6,
		AboveHighLimit = 7,
		WithinThreshold = 8,
		BelowLowThreshold = 9,
		AboveHighThreshold = 10
	};

	/**
	 * The type of check that a parameter monitoring definition performs.
	 */
	enum class CheckType : uint8_t { 
		Limit = 1,
		ExpectedValue = 2,
		Delta = 3 
	};

	/**
	 * A checking status transition, as recorded in the check transition list (6.12.3.6.3d of ECSS-E-ST-70-41C).
	 */
	struct PMONTransition {
		/**
		 * The previously established checking status.
		 */
		CheckingStatus previousStatus;

		/**
		 * The newly established checking status.
		 */
		CheckingStatus currentStatus;

		/**
		 * The sampling time of the first check that gave the new checking status (note 3 to 6.12.3.12f of ECSS-E-ST-70-41C).
		 */
		Time::DefaultCUC time;

		/**
		 * The value of the monitored parameter in the check that established the new checking status (note 1 to
		 * 6.12.3.12f of ECSS-E-ST-70-41C).
		 */
		double value;
	};

	/**
	 * The event definition ID that means no event report to generate (Figures 8-115 to 8-117 of ECSS-E-ST-70-41C).
	 */
	static constexpr EventDefinitionId NoEventDefinitionId = 0;

	/**
	 * Returns true for the checking statuses whose transitions the out-of-limits report includes (6.12.3.12c to
	 * 6.12.3.12e of ECSS-E-ST-70-41C).
	 */
	static bool isOutOfLimits(CheckingStatus status) {
		return status == UnexpectedValue || status == BelowLowLimit || status == AboveHighLimit ||
		       status == BelowLowThreshold || status == AboveHighThreshold;
	}

	/**
	 * Returns the number of consecutive checks with the same result that need to be conducted in order to set a new Parameter Monitoring Status.
	 */
	PMONRepetitionNumber getRepetitionNumber() const {
		return repetitionNumber;
	}

	/**
	 * Returns True if Monitoring is enabled, False otherwise.
	 */
	bool isMonitoringEnabled() const {
		return monitoringEnabled;
	}

	/**
	 * Returns the number of consecutive checks with the same result that have been conducted so far.
	 */
	PMONRepetitionNumber getRepetitionCounter() const {
		return repetitionCounter;
	}

	/**
	 * Returns the current Check Type.
	 */
	CheckType getCheckType() const {
		return checkType;
	}

	/**
	 * Returns the current Checking Status.
	 */
	CheckingStatus getCheckingStatus() const {
		return currentCheckingStatus;
	}
	/**
	 * Sets the current Checking Status.
	 */
	void setCheckingStatus(PMON::CheckingStatus status) {
		currentCheckingStatus = status;
	}

	/**
	* Returns the checking status that will be established once the repetition counter reaches the
	* repetition number.
	*/
	CheckingStatus getNextCheckingStatus() const {
		return nextCheckingStatus;
	}

	/**
	* Sets the repetition number 
	*/
	void setRepetitionNumber(PMONRepetitionNumber number) {
		repetitionNumber = number;
	}

	/**
	* Sets the repetition counter 
	*/
	void setRepetitionCounter(PMONRepetitionNumber counter) {
		repetitionCounter = counter;
	}

	/**
	* Sets monitoring to enabled or disabled
	*/
	void setMonitoringEnabled(bool enabled) {
		monitoringEnabled = enabled;
	}
	/**
	* Gets a span of the currently recorded check transitions
	*/
	etl::span<const PMONTransition> getCheckTransitions() const {
		return checkTransitions;
	}
	/**
	* Removes the recorded check transitions (6.12.3.7b.3 of ECSS-E-ST-70-41C).
	*/
	void clearCheckTransitions() {
		checkTransitions.clear();
	}
	/**
	* Gets the Id of the monitored parameter
	*/
	ParameterId getMonitoredParameterId() const {
		return monitoredParameterId;
	}

	/**
	 * Pure virtual function to be implemented by derived classes for performing the specific check.
	 * The function updates PMON::checkingStatus based on the result of the check.
	 *
	 * This function is expected to be called by the periodic monitoring system, which is responsible for
	 * invoking the check on each monitored parameter at regular intervals. It ensures that parameters are
	 * within their defined limits, match expected values, or have acceptable delta changes over time.
	 *
	 * After the check, the function compares the new status - the one defined by the comparison of the current value of the paramter
	 * to the expected/limits/deltas - to the previously tracked checking status - the  one that the repetition counter refers to.
	 *
	 * If they are the same, the repetition counter is incremented. If they are different, the repetition counter is reset to 1.
	 * If the repetition counter exceeds the repetition number, then the tracked checking status is set as the `currentCheckingStatus`
	 * and an event might be raised if the transition is related to an event.
	 *
	 * @note
	 * It is crucial that this function is called periodically and consistently every @ref ECSSMonitoringFrequency to ensure the
	 * reliability of the monitoring system. Irregular calls or missed checks can lead to incorrect status updates and potentially
	 * missed parameter anomalies.
	 *
	 * @note
	 * This function does not ensure that a monitoring definition is _enabled_. It will
	 * perform a check even if the PMON definition is _disabled_.
	 *
	 */
	virtual void performCheck() = 0;

	/**
	 * Returns the event definition identifier associated with transitions into the given checking status,
	 * as per requirement 6.12.3.3j of ECSS-E-ST-70-41C. Checking statuses that have no associated event
	 * definition return an empty optional.
	 */
	virtual etl::optional<EventDefinitionId> getEventDefinitionForStatus(CheckingStatus status) const = 0;

	etl::reference_wrapper<ParameterBase> monitoredParameter;

protected:
	/**
	 * @param monitoredParameterId is assumed to be correct and not checked.
	 * @param repetitionNumber the repetition number that the repetition counter must reach to change the established checking status
	 * @param checkType the check type of this PMON
	 *
	 */
	PMON(ParameterId monitoredParameterId, PMONRepetitionNumber repetitionNumber, CheckType checkType);

	/**
	 * Updates the PMON after a check has been performed. 
	 * More specifically, it updates the repetition counter and the check transition list.
	 * If the transition is connected with an event definition, it also raises the corresponding event, connecting it to ST05 & ST19.
	 * @attention to be called in the performCheck() function of the derived classes.
	 * @param newCheckingStatus The current checking status.
	 * @param value The value of the monitored parameter that the check used.
	 */
	void updateAfterCheck(CheckingStatus newCheckingStatus, double value);

	ParameterId monitoredParameterId;

	/**
	 * The number of consecutive checks with the same result that need to be conducted in order to set a new Parameter Monitoring Status.
	 */
	PMONRepetitionNumber repetitionNumber;

	/**
	 * The number of consecutive checks with the same result that have been conducted so far.
	 */
	PMONRepetitionNumber repetitionCounter = 0;

	/**
	 * If false, the parameter of this PMON will not be checked, and no events will be generated if it goes off-bounds.
	 */
	bool monitoringEnabled = false;

	/**
	 * The established checking status of this monitoring definition (6.12.3.4d of ECSS-E-ST-70-41C).
	 */
	CheckingStatus currentCheckingStatus = Unchecked;

	/**
	 * The list of Checking Statuses that have been recorded so far.
	 */
	etl::vector<PMONTransition, CheckTransitionListSize> checkTransitions = {};

	/**
	 * The check type of this monitoring definition, set by the child classes to differentiate between class types
	 */
	CheckType checkType;

	/**
	 * The checking status that can possibly replace the current one, if the repetition counter reaches the repetition number.
	 * The repetition counter refers to the number of times this new possible checking status has appeared consecutively.
	 */
	CheckingStatus nextCheckingStatus = Unchecked;

private:
	/**
	 * The sampling time of the first of the consecutive checks that the repetition counter counts.
	 */
	Time::DefaultCUC firstSampleTime;

	/**
	 * Returns the auxiliary data of the event raised for a check transition, in the form
	 * "ID <monitored parameter ID> from <previous checking status> to <new checking status>".
	 */
	static String<ECSSEventDataAuxiliaryMaxSize> transitionEventData(ParameterId parameterId, const PMONTransition& transition);
};

/**
 * Contains the variables specific to Parameter Monitoring definitions of expected value check type.
 */
class PMONExpectedValueCheck : public PMON {
public:
	
	explicit PMONExpectedValueCheck(ParameterId monitoredParameterId, PMONRepetitionNumber repetitionNumber, PMONExpectedValue expectedValue,
	                                PMONBitMask mask, EventDefinitionId unexpectedValueEvent)
	    : PMON(monitoredParameterId, repetitionNumber, CheckType::ExpectedValue),
	      expectedValue(expectedValue),
	      mask(mask),
	      unexpectedValueEvent(unexpectedValueEvent) {
	}

	/**
	 * Returns the value of the bit mask used in an Expected Value Check.
	 */
	PMONBitMask getMask() const {
		return mask;
	}

	/**
	 * Returns the value resulting from applying the bit mask.
	 */
	PMONExpectedValue getExpectedValue() const {
		return expectedValue;
	}

	/**
	 * Returns the Id of an Unexpected Value Event.
	 */
	EventDefinitionId getUnexpectedValueEvent() const {
		return unexpectedValueEvent;
	}

	/**
	 * @brief Performs the check for the PMONExpectedValueCheck class.
	 *
	 * This function first retrieves the current value of the monitored parameter and applies the bit mask to it.
	 * It then compares the masked value to the expected value. If they match, the checking status is set to ExpectedValue.
	 * If they don't match, the checking status is set to UnexpectedValue.
	 *
	 * @note This function overrides the pure virtual function in the base PMON class.
	 */
	void performCheck() override {
		auto currentValueAsUint64 = monitoredParameter.get().getValueAsUint64();
		uint64_t maskedValue = currentValueAsUint64 & getMask();
		const double currentValue = monitoredParameter.get().getValueAsDouble();

		if (maskedValue == getExpectedValue()) {
			updateAfterCheck(ExpectedValue, currentValue);
		} else {
			updateAfterCheck(UnexpectedValue, currentValue);
		}
	}

	/**
	* Sets the expected value
	*/ 
	void setExpectedValue(PMONExpectedValue value) {
		expectedValue = value;
	}

	/**
	* Sets the unexpected value event
	*/
	void setUnexpectedValueEvent(EventDefinitionId value) {
		unexpectedValueEvent = value;
	}
	/**
	* Sets the bit mask
	*/
	void setMask(PMONBitMask value) {
		mask = value;
	}

	etl::optional<EventDefinitionId> getEventDefinitionForStatus(CheckingStatus status) const override {
		if (status == UnexpectedValue) {
			return unexpectedValueEvent;
		}
		return etl::nullopt;
	}

	/**
	 * Returns the expected value for a transition to or from UnexpectedValue, and 0 for any other transition (note 2 to
	 * 6.12.3.12f of ECSS-E-ST-70-41C).
	 */
	PMONExpectedValue getLimitCrossed(const PMONTransition& transition) const {
		if (transition.currentStatus == UnexpectedValue || transition.previousStatus == UnexpectedValue) {
			return expectedValue;
		}
		return 0;
	}

private:
	PMONExpectedValue expectedValue;
	PMONBitMask mask;
	EventDefinitionId unexpectedValueEvent;
};

/**
 * Contains the variables specific to Parameter Monitoring definitions of limit check type.
 */
class PMONLimitCheck : public PMON {
public:
	
	explicit PMONLimitCheck(ParameterId monitoredParameterId, PMONRepetitionNumber repetitionNumber, PMONLimit lowLimit,
	                        EventDefinitionId belowLowLimitEvent, PMONLimit highLimit, EventDefinitionId aboveHighLimitEvent)
	    : PMON(monitoredParameterId, repetitionNumber, CheckType::Limit), lowLimit(lowLimit), belowLowLimitEvent(belowLowLimitEvent), highLimit(highLimit),
	      aboveHighLimitEvent(aboveHighLimitEvent) {
	}

	/**
	 * Returns the value of the Low PMONLimit used on a PMONLimit Check.
	 */
	PMONLimit getLowLimit() const {
		return lowLimit;
	}

	/**
	 * Returns the Id of a Below Low PMONLimit Event.
	 */
	EventDefinitionId getBelowLowLimitEvent() const {
		return belowLowLimitEvent;
	}

	/**
	 * Returns the value of the High PMONLimit used on a PMONLimit Check.
	 */
	PMONLimit getHighLimit() const {
		return highLimit;
	}

	/**
	 * Returns the Id of a High PMONLimit Event.
	 */
	EventDefinitionId getAboveHighLimitEvent() const {
		return aboveHighLimitEvent;
	}

	/**
	 * Sets the value of the Low PMONLimit used on a PMONLimit Check.
	 */
	void setLowLimit(PMONLimit limit) {
		lowLimit = limit;
	}

	/**
	 * Sets the Id of a Below Low PMONLimit Event.
	 */
	void setBelowLowLimitEvent(EventDefinitionId value) {
		belowLowLimitEvent = value;
	}

	/**
	 * Sets the value of the High PMONLimit used on a PMONLimit Check.
	 */
	void setHighLimit(PMONLimit limit) {
		highLimit = limit;
	}

	/**
	 * Sets the Id of a High PMONLimit Event.
	 */
	void setAboveHighLimitEvent(EventDefinitionId value) {
		aboveHighLimitEvent = value;
	}

	etl::optional<EventDefinitionId> getEventDefinitionForStatus(CheckingStatus status) const override {
		if (status == BelowLowLimit) {
			return belowLowLimitEvent;
		}
		if (status == AboveHighLimit) {
			return aboveHighLimitEvent;
		}
		return etl::nullopt;
	}

	/**
	 * Returns the limit that a transition crosses: the limit of its new checking status if that is out of limits, or
	 * else the limit of its previous one. Returns 0 if neither checking status is out of limits (note 2 to 6.12.3.12f
	 * of ECSS-E-ST-70-41C).
	 */
	PMONLimit getLimitCrossed(const PMONTransition& transition) const {
		const CheckingStatus status = isOutOfLimits(transition.currentStatus) ? transition.currentStatus : transition.previousStatus;
		if (status == BelowLowLimit) {
			return lowLimit;
		}
		if (status == AboveHighLimit) {
			return highLimit;
		}
		return 0;
	}

	/**
	 * @brief Performs the check for the PMONLimitCheck class.
	 *
	 * This function first retrieves the current value of the monitored parameter.
	 * It then checks if the current value is below the low limit, above the high limit, or within the limits.
	 * Depending on the comparison, it sets the checking status to BelowLowLimit, AboveHighLimit, or WithinLimits.
	 * If the current value is NaN, it sets the checking status to Invalid.
	 *
	 * @note This function overrides the pure virtual function in the base PMON class.
	 */
	void performCheck() override {
		auto currentValue = monitoredParameter.get().getValueAsDouble();
		if ((getLowLimit() <= currentValue) && (currentValue <= getHighLimit())) {
			updateAfterCheck(WithinLimits, currentValue);
		} else if (currentValue < getLowLimit()) {
			updateAfterCheck(BelowLowLimit, currentValue);
		} else if (currentValue > getHighLimit()) {
			updateAfterCheck(AboveHighLimit, currentValue);
		} else {
			updateAfterCheck(Invalid, currentValue);
		}
	}

private:
	PMONLimit lowLimit;
	EventDefinitionId belowLowLimitEvent;
	PMONLimit highLimit;
	EventDefinitionId aboveHighLimitEvent;
};

/**
 * Contains the variables specific to Parameter Monitoring definitions of delta check type.
 */
class PMONDeltaCheck : public PMON {

public:
	explicit PMONDeltaCheck(ParameterId monitoredParameterId, PMONRepetitionNumber repetitionNumber,
	                        NumberOfConsecutiveDeltaChecks numberOfConsecutiveDeltaChecks, DeltaThreshold lowDeltaThreshold,
	                        EventDefinitionId belowLowThresholdEvent, DeltaThreshold highDeltaThreshold,
	                        EventDefinitionId aboveHighThresholdEvent)
	    : PMON(monitoredParameterId, repetitionNumber, CheckType::Delta), numberOfConsecutiveDeltaChecks(numberOfConsecutiveDeltaChecks), lowDeltaThreshold(lowDeltaThreshold),
	      belowLowThresholdEvent(belowLowThresholdEvent), highDeltaThreshold(highDeltaThreshold),
	      aboveHighThresholdEvent(aboveHighThresholdEvent), previousValue(0.0) {
	}

	/**
	 * Returns the number of consecutive Delta Checks.
	 */
	NumberOfConsecutiveDeltaChecks getNumberOfConsecutiveDeltaChecks() const {
		return numberOfConsecutiveDeltaChecks;
	}

	/**
	 * Returns the value of the Low Threshold used on a Delta Check.
	 */
	DeltaThreshold getLowDeltaThreshold() const {
		return lowDeltaThreshold;
	}

	/**
	 * Returns the Id of a Below Low Threshold Event.
	 */
	EventDefinitionId getBelowLowThresholdEvent() const {
		return belowLowThresholdEvent;
	}

	/**
	 * Returns the value of the High Threshold used on a Delta Check.
	 */
	DeltaThreshold getHighDeltaThreshold() const {
		return highDeltaThreshold;
	}

	/**
	 * Returns the Id of an Above High Threshold Event.
	 */
	EventDefinitionId getAboveHighThresholdEvent() const {
		return aboveHighThresholdEvent;
	}

	/**
	 * Sets the number of consecutive Delta Checks.
	 */
	void setNumberOfConsecutiveDeltaChecks(NumberOfConsecutiveDeltaChecks value) {
		numberOfConsecutiveDeltaChecks = value;
	}

	/**
	 * Sets the value of the Low Threshold used on a Delta Check.
	 */
	void setLowDeltaThreshold(DeltaThreshold value) {
		lowDeltaThreshold = value;
	}

	/**
	 * Sets the Id of a Below Low Threshold Event.
	 */
	void setBelowLowThresholdEvent(EventDefinitionId value) {
		belowLowThresholdEvent = value;
	}

	/**
	 * Sets the value of the High Threshold used on a Delta Check.
	 */
	void setHighDeltaThreshold(DeltaThreshold value) {
		highDeltaThreshold = value;
	}

	/**
	 * Sets the Id of an Above High Threshold Event.
	 */
	void setAboveHighThresholdEvent(EventDefinitionId value) {
		aboveHighThresholdEvent = value;
	}

	/**
	 * This method updates the last value and timestamp of the PMONDeltaCheck object.
	 */
	void updatePreviousValueAndTimestamp(double newValue, const Time::DefaultCUC& newTimestamp) {
		previousValue = newValue;
		previousTimestamp = newTimestamp;
	}

	/**
	 * Returns the delta per second between the current value and the previous one.
	 * If the time since the previous value is zero or negative, it returns NaN.
	 */
	double getDeltaPerSecond(double currentValue) const {
		if (previousTimestamp.has_value()) {
			double delta = currentValue - previousValue;
			auto duration = TimeGetter::getCurrentTimeDefaultCUC() - *previousTimestamp;
			double deltaSeconds = std::chrono::duration<double>(duration).count();

			if (deltaSeconds <= 0) {
				return std::numeric_limits<double>::quiet_NaN();
			}
			return delta / deltaSeconds;
		}
		return 0;
	}

	/**
	 * This method checks if the PMON has a previous value by verifying if the previous timestamp has value.
	 */
	bool hasOldValue() const {
		return previousTimestamp.has_value();
	}

	etl::optional<EventDefinitionId> getEventDefinitionForStatus(CheckingStatus status) const override {
		if (status == BelowLowThreshold) {
			return belowLowThresholdEvent;
		}
		if (status == AboveHighThreshold) {
			return aboveHighThresholdEvent;
		}
		return etl::nullopt;
	}

	/**
	 * Returns the delta threshold that a transition crosses: the threshold of its new checking status if that is out of
	 * the thresholds, or else the threshold of its previous one. Returns 0 if neither checking status is out of the
	 * thresholds (note 2 to 6.12.3.12f of ECSS-E-ST-70-41C).
	 */
	DeltaThreshold getLimitCrossed(const PMONTransition& transition) const {
		const CheckingStatus status = isOutOfLimits(transition.currentStatus) ? transition.currentStatus : transition.previousStatus;
		if (status == BelowLowThreshold) {
			return lowDeltaThreshold;
		}
		if (status == AboveHighThreshold) {
			return highDeltaThreshold;
		}
		return 0;
	}

	/**
	 * @brief Performs the check for the PMONDeltaCheck class.
	 *
	 * This function first retrieves the current value of the monitored parameter and the current timestamp.
	 * If there is a previous value, it calculates the delta per second between the current and previous values.
	 * Depending on the delta per second, it sets the checking status to BelowLowThreshold, AboveHighThreshold, or WithinThreshold,
	 * given that the repetition number for each status has been reached.
	 * If there is no previous value or the delta per second is NaN, it sets the checking status to Invalid.
	 *
	 * After the check, the function updates the previous value and timestamp to the current ones.
	 *
	 * @note This function overrides the pure virtual function in the base PMON class.
	 * @note The delta check is performed on the actual difference between the previous and the current
	 * value ($\Delta = \mathrm{current} - \mathrm{last}$). No absolute value is considered.
	 */
	void performCheck() override {
		CheckingStatus newCheckingStatus = Invalid;
		auto currentValue = monitoredParameter.get().getValueAsDouble();
		auto currentTimestamp = TimeGetter::getCurrentTimeDefaultCUC();

		if (hasOldValue()) {
			double deltaPerSecond = getDeltaPerSecond(currentValue);
			if ((getLowDeltaThreshold() <= deltaPerSecond) && (deltaPerSecond <= getHighDeltaThreshold())) {
				newCheckingStatus = WithinThreshold;
			} else if (deltaPerSecond < getLowDeltaThreshold()) {
				newCheckingStatus = BelowLowThreshold;
			} else if (deltaPerSecond > getHighDeltaThreshold()) {
				newCheckingStatus = AboveHighThreshold;
			} else {
				newCheckingStatus = Invalid;
			}
		} else {
			// The first check has no previous value to take a delta from (6.12.3.2.2c of the standard).
			// Counting that single check towards the repetition number would leave the status at Unchecked.
			currentCheckingStatus = Invalid;
		}

		updatePreviousValueAndTimestamp(currentValue, currentTimestamp);

		updateAfterCheck(newCheckingStatus, currentValue);
	}

private:
	NumberOfConsecutiveDeltaChecks numberOfConsecutiveDeltaChecks;
	DeltaThreshold lowDeltaThreshold;
	EventDefinitionId belowLowThresholdEvent;
	DeltaThreshold highDeltaThreshold;
	EventDefinitionId aboveHighThresholdEvent;
	double previousValue;
	etl::optional<Time::DefaultCUC> previousTimestamp;
};
