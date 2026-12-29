#pragma once
#include <algorithm>
#include <cstdint>
#include "ECSS_Definitions.hpp"
#include "Helpers/PMON.hpp"
#include "Helpers/Parameter.hpp"
#include "Message.hpp"
#include "Service.hpp"
#include "etl/array.h"
#include "etl/functional.h"
#include "etl/list.h"
#include "etl/flat_map.h"
#include "etl/vector.h"

/**
 * Implementation of the ST[12] parameter statistics reporting service, as defined in ECSS-E-ST-70-41C.
 * @ingroup Services
 * @author Konstantinos Michopoulos <konstantinos.michopoulos@gmail.com>
 * @author Thomas Pravinos <tompravi99@gmail.com>
 * @author Athanasios Theocharis <athatheoc@gmail.com>
 */
class OnBoardMonitoringService : public Service {
private:
	/**
	 * Flat map storing the parameter monitoring definitions.
	 */
	etl::flat_map<PMONDefinitionId, etl::reference_wrapper<PMON>, ECSSMaxMonitoringDefinitions> parameterMonitoringList;

	/**
	 * Storage for the limit checks that parameterMonitoringList refers to. A slot is reused once no definition refers
	 * to it, so the storage never needs more slots than the list has entries.
	 */
	etl::vector<PMONLimitCheck, ECSSMaxMonitoringDefinitions> limitChecks;

	/**
	 * Storage for the expected value checks that parameterMonitoringList refers to, reused like limitChecks.
	 */
	etl::vector<PMONExpectedValueCheck, ECSSMaxMonitoringDefinitions> expectedValueChecks;

	/**
	 * Storage for the delta checks that parameterMonitoringList refers to, reused like limitChecks.
	 */
	etl::vector<PMONDeltaCheck, ECSSMaxMonitoringDefinitions> deltaChecks;

	/**
	 * The fields that start each TC[12,5] and TC[12,7] instruction.
	 */
	struct InstructionHeader {
		PMONDefinitionId PMONId;
		ParameterId monitoredParameterId;
		PMONRepetitionNumber repetitionNumber;
		PMON::CheckType checkType;
	};

	/**
	 * The size of an InstructionHeader in a request.
	 */
	static constexpr uint16_t InstructionHeaderSize = sizeof(PMONDefinitionId) + sizeof(ParameterId) + sizeof(PMONRepetitionNumber) + sizeof(PMON::CheckType);

	/**
	 * @return true if a definition in the parameter monitoring list refers to the check.
	 */
	bool isInParameterMonitoringList(const PMON& check) const {
		return std::any_of(parameterMonitoringList.begin(), parameterMonitoringList.end(),
		                   [&check](const auto& definition) { return &definition.second.get() == &check; });
	}

	/**
	 * Copies the check into a slot that no definition refers to, and adds it to the parameter monitoring list. A check
	 * that holds check transitions brings them along.
	 */
	template <typename Check>
	void addPMON(PMONDefinitionId PMONId, etl::ivector<Check>& checks, const Check& check) {
		if (not ASSERT_INTERNAL(not parameterMonitoringList.full(), ErrorHandler::InternalErrorType::MapFull)) {
			return;
		}
		if (not ASSERT_INTERNAL(not parameterMonitoringList.contains(PMONId), ErrorHandler::InternalErrorType::DuplicateMapKey)) {
			return;
		}
		auto slot = checks.begin();
		while (slot != checks.end() and isInParameterMonitoringList(*slot)) {
			slot++;
		}
		if (slot == checks.end()) {
			checks.push_back(check);
			slot = &checks.back();
		} else {
			*slot = check;
		}
		parameterMonitoringList.insert({PMONId, etl::ref<PMON>(*slot)});
		reportCheckTransitionsIfFull();
	}

	/**
	 * Checks that the check type of a TC[12,5] or TC[12,7] instruction is known, and that the request contains the
	 * check type dependent criteria of that instruction.
	 *
	 * @return True: if the criteria of the instruction can be read.
	 */
	static bool canReadCriteria(const Message& message, PMON::CheckType checkType);

	/**
	 * Reads the fields that start a TC[12,5] or TC[12,7] instruction, and checks that the request contains the rest of
	 * the instruction.
	 *
	 * @return The fields, if the request contains the whole instruction and its check type is known.
	 */
	static etl::optional<InstructionHeader> readInstructionHeader(Message& message);

	/**
	 * Performs the error checking of a TC[12,5] instruction that does not depend on its check type.
	 *
	 * @return True: if the instruction passes all the necessary error checking.
	 */
	bool canAddDefinition(const Message& message, PMONDefinitionId PMONId, ParameterId monitoredParameterId) const;

	/**
	 * Performs the error checking of a TC[12,7] instruction that does not depend on its check type's criteria.
	 *
	 * @return The definition to modify, if the instruction passes all the necessary error checking.
	 */
	etl::optional<etl::reference_wrapper<PMON>> findDefinitionToModify(const Message& message, PMONDefinitionId PMONId, ParameterId monitoredParameterId, PMON::CheckType checkType) const;

	/**
	 * If true, parameter monitoring is enabled
	 */
	bool parameterMonitoringFunctionStatus;

	/**
	 * The number of monitoring intervals since a check recorded the first transition of the check transition list.
	 */
	uint16_t intervalsSinceFirstTransition = 0;

	/**
	 * @return The number of check transitions that the definitions in the parameter monitoring list hold.
	 */
	uint16_t countCheckTransitions() const;

	/**
	 * @return The number of check transitions that the out-of-limits report includes.
	 */
	uint16_t countOutOfLimitsTransitions() const;

	/**
	 * Appends the notification of a check transition to a TM[12,11] out-of-limits report or a TM[12,12] check
	 * transition report (Figures 8-128 and 8-129 of ECSS-E-ST-70-41C).
	 */
	static void appendCheckTransitionNotification(Message& report, PMONDefinitionId PMONId, const PMON& pmon,
	                                              const PMON::PMONTransition& transition);

	/**
	 * Generates a TM[12,12] check transition report with the check transitions of every definition, and removes
	 * them from the check transition list (6.12.3.7b of ECSS-E-ST-70-41C).
	 */
	void reportCheckTransitions();

	/**
	 * Generates a TM[12,12] check transition report if the definition holds check transitions. TC[12,6] and TC[12,7]
	 * call it before they delete or modify the definition. The report then shows each transition with the definition
	 * that recorded it.
	 */
	void reportCheckTransitionsBeforeChange(const PMON& pmon);

	/**
	 * Load the platform's monitoring definitions from its registered parameters.
	 */
	void initializeMonitoringDefinitions();

public:
	inline static constexpr ServiceTypeNum ServiceType = 12;

	enum MessageType : uint8_t {
		EnableParameterMonitoringDefinitions = 1,
		DisableParameterMonitoringDefinitions = 2,
		ChangeMaximumTransitionReportingDelay = 3,
		DeleteAllParameterMonitoringDefinitions = 4,
		AddParameterMonitoringDefinitions = 5,
		DeleteParameterMonitoringDefinitions = 6,
		ModifyParameterMonitoringDefinitions = 7,
		ReportParameterMonitoringDefinitions = 8,
		ParameterMonitoringDefinitionReport = 9,
		ReportOutOfLimits = 10,
		OutOfLimitsReport = 11,
		CheckTransitionReport = 12,
		ReportStatusOfParameterMonitoringDefinition = 13,
		ParameterMonitoringDefinitionStatusReport = 14,
		EnableParameterMonitoringFunctions = 15,
		DisableParameterMonitoringFunctions = 16,
	};

	OnBoardMonitoringService() : OnBoardMonitoringService(true) {}

	explicit OnBoardMonitoringService(const bool initialParameterMonitoringFunctionStatus)
	    : parameterMonitoringFunctionStatus(initialParameterMonitoringFunctionStatus) {
		serviceType = ServiceType;
		initializeMonitoringDefinitions();
	}

	/**
	 * The maximum transition reporting delay (6.12.3.7d of ECSS-E-ST-70-41C), in monitoring intervals
	 * (ECSSMonitoringFrequency).
	 */
	uint16_t maximumTransitionReportingDelay = 0;

	/**
	 * Adds a new Parameter Monitoring Limit Check to the parameter monitoring list.
	 */
	void addPMONLimitCheck(PMONDefinitionId PMONId, const PMONLimitCheck& limitCheck) {
		addPMON(PMONId, limitChecks, limitCheck);
	}


	/**
	 * Adds a new Parameter Monitoring Expected Value Check to the parameter monitoring list.
	 */
	void addPMONExpectedValueCheck(PMONDefinitionId PMONId, const PMONExpectedValueCheck& expectedValueCheck) {
		addPMON(PMONId, expectedValueChecks, expectedValueCheck);
	}

	/**
	 * Adds a new Parameter Monitoring Delta Check to the parameter monitoring list.
	 */
	void addPMONDeltaCheck(PMONDefinitionId PMONId, const PMONDeltaCheck& deltaCheck) {
		addPMON(PMONId, deltaChecks, deltaCheck);
	}

	/**
	 * This function clears the Parameter Monitoring List map.
	 */
	void clearParameterMonitoringList() {
		parameterMonitoringList.clear();
	}

	/**
	 * @param PMONId
	 * @return Parameter Monitoring definition
	 */
	etl::reference_wrapper<PMON> getPMONDefinition(PMONDefinitionId PMONId) {
		return parameterMonitoringList.at(PMONId);
	}

	/**
	 * @return true if PMONList is empty.
	 */
	bool isPMONListEmpty() {
		return parameterMonitoringList.empty();
	}

	/**
	 * @return The number of occurrences of the specified key in the parameter monitoring list.
	 */
	uint16_t getCount(PMONDefinitionId key) const {
		return parameterMonitoringList.count(key);
	}

	/**
	 * Checks all PMON objects in the parameter monitoring list if they are enabled.
	 * This function iterates through all PMON objects in the parameter monitoring list
	 * and calls the performCheck method for each enabled PMON.
	 *
	 * It generates a TM[12,12] check transition report maximumTransitionReportingDelay monitoring intervals after the
	 * first check transition (6.12.3.7d.2 of ECSS-E-ST-70-41C). The delay also counts while the parameter monitoring
	 * function is disabled.
	 */
	void checkAll();

	/**
	 * Generates a TM[12,12] check transition report once the definitions hold CheckTransitionListSize check
	 * transitions (6.12.3.7d.1 of ECSS-E-ST-70-41C). PMON::updateAfterCheck calls it after each transition it records.
	 */
	void reportCheckTransitionsIfFull();

	/**
	 * Enables the PMON definitions which correspond to the ids in TC[12,1].
	 */
	void enableParameterMonitoringDefinitions(Message& message);

	/**
	 * Disables the PMON definitions which correspond to the ids in TC[12,2].
	 */
	void disableParameterMonitoringDefinitions(Message& message);

	/**
	 * TC[12,3]
	 * Changes the maximum time between two transition reports.
	 */
	void changeMaximumTransitionReportingDelay(Message& message);

	/**
	 * TC[12,4]
	 * Deletes all the PMON definitions in the PMON list.
	 */
	void deleteAllParameterMonitoringDefinitions(const Message& message);

	/**
	 * TC[12,5]
	 * Adds a parameter monitoring definition for each valid instruction. Each rejected instruction gets a failed start
	 * of execution notification. An instruction with an unknown check type, or one that the request ends inside, also
	 * ends the request.
	 */
	void addParameterMonitoringDefinitions(Message& message);

	/**
	 * TC[12,6]
	 */
	void deleteParameterMonitoringDefinitions(Message& message);

	/**
	 * TC[12,7]
	 * Modifies the parameter monitoring definition of each valid instruction. Each rejected instruction gets a failed
	 * start of execution notification. An instruction with an unknown check type, or one that the request ends inside,
	 * also ends the request.
	 */
	void modifyParameterMonitoringDefinitions(Message& message);

	/**
	 * TC[12,8]
	 */
	void reportParameterMonitoringDefinitions(Message& message);

	/**
	 * TC[12,10] report the out-of-limits, generating a TM[12,11] out-of-limits report with a notification for each
	 * check transition to an out-of-limit checking status (6.12.3.12 of ECSS-E-ST-70-41C).
	 * The reported transitions stay in the check transition list.
	 * @param message The TC message
	 */
	void reportOutOfLimits(const Message& message);

	/**
	 * TC[12,13] report the status of each parameter monitoring definition, generating a TM[12,14] parameter
	 * monitoring definition status report that contains the identifier and the PMON status (enabled/disabled)
	 * of every definition in the parameter monitoring list.
	 * @param message The TC message
	 */
	void reportStatusOfParameterMonitoringDefinition(const Message& message);

	/**
	 * TC[12,15] enable the parameter monitoring function. While the function is disabled, the parameter
	 * monitoring process (checkAll) does not perform any checks. Enabling it sets the checking status of each
	 * enabled definition to unchecked and resets its repetition counter, as per 6.12.3.5.1c.
	 * @param message The TC message
	 */
	void enableParameterMonitoringFunction(const Message& message);

	/**
	 * TC[12,16] disable the parameter monitoring function.
	 * @param message The TC message
	 */
	void disableParameterMonitoringFunction(const Message& message);

	/**
	 * It is responsible to call the suitable function that executes a telecommand packet. The source of that packet
	 * is the ground station.
	 *
	 * @note This function is called from the main execute() that is defined in the file MessageParser.hpp
	 * @param message Contains the necessary parameters to call the suitable subservice
	 */
	void execute(Message& message);

	/**
	 * @return The current status of parameter monitoring function
	 */
	bool getParameterMonitoringFunctionStatus() const {
		return parameterMonitoringFunctionStatus;
	}
};

