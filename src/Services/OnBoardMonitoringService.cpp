#include "ECSS_Configuration.hpp"
#ifdef SERVICE_ONBOARDMONITORING
#include "Message.hpp"
#include "ServicePool.hpp"
#include "Services/OnBoardMonitoringService.hpp"

void OnBoardMonitoringService::enableParameterMonitoringDefinitions(Message& message) {
	if (!message.assertTC(ServiceType, EnableParameterMonitoringDefinitions)) {
		return;
	}

	uint16_t const numberOfPMONDefinitions = message.readUint16();
	for (uint16_t i = 0; i < numberOfPMONDefinitions; i++) {
		const ParameterId currentId = message.read<ParameterId>();
		auto definition = parameterMonitoringList.find(currentId);
		if (definition == parameterMonitoringList.end()) {
			ErrorHandler::reportError(
			    message, ErrorHandler::ExecutionStartErrorType::GetNonExistingParameterMonitoringDefinition);
			continue;
		}
		// As per 6.12.3.8.1g of ECSS-E-ST-70-41C, enabling a definition resets its repetition counter,
		// without affecting its checking status.
		definition->second.get().setRepetitionCounter(0);
		definition->second.get().setMonitoringEnabled(true);
	}
}

void OnBoardMonitoringService::disableParameterMonitoringDefinitions(Message& message) {
	if (!message.assertTC(ServiceType, DisableParameterMonitoringDefinitions)) {
		return;
	}

	uint16_t const numberOfPMONDefinitions = message.readUint16();
	for (uint16_t i = 0; i < numberOfPMONDefinitions; i++) {
		const ParameterId currentId = message.read<ParameterId>();
		auto definition = parameterMonitoringList.find(currentId);
		if (definition == parameterMonitoringList.end()) {
			ErrorHandler::reportError(
			    message, ErrorHandler::ExecutionStartErrorType::GetNonExistingParameterMonitoringDefinition);
			continue;
		}
		definition->second.get().setMonitoringEnabled(false);
		definition->second.get().setCheckingStatus(PMON::Unchecked);
	}
}

void OnBoardMonitoringService::changeMaximumTransitionReportingDelay(Message& message) {
	if (!message.assertTC(ServiceType, ChangeMaximumTransitionReportingDelay)) {
		return;
	}
	maximumTransitionReportingDelay = message.readUint16();
}

void OnBoardMonitoringService::deleteAllParameterMonitoringDefinitions(const Message& message) { // NOLINT (readability-convert-member-functions-to-const)
	if (!message.assertTC(ServiceType, DeleteAllParameterMonitoringDefinitions)) {
		return;
	}
	if (parameterMonitoringFunctionStatus) {
		ErrorHandler::reportError(
		    message,
		    ErrorHandler::ExecutionStartErrorType::InvalidRequestToDeleteAllParameterMonitoringDefinitions);
		return;
	}
	parameterMonitoringList.clear();
}

void OnBoardMonitoringService::addParameterMonitoringDefinitions(Message& message) {
	if (!message.assertTC(ServiceType, AddParameterMonitoringDefinitions)) {
		return;
	}

	uint16_t numberOfIds = message.readUint16();

	for (uint16_t i = 0; i < numberOfIds; i++) {
		ParameterId currentPMONId = message.read<ParameterId>();
		ParameterId currentMonitoredParameterId = message.read<ParameterId>();
		PMONRepetitionNumber currentPMONRepetitionNumber = message.read<PMONRepetitionNumber>();
		uint16_t checkTypeValue = message.readEnum8();
		auto currentCheckType = static_cast<PMON::CheckType>(checkTypeValue);

		auto parameterToBeAdded = Services.parameterManagement.getParameter(currentMonitoredParameterId);
		if (!parameterToBeAdded) {
			ErrorHandler::reportError(message, ErrorHandler::ExecutionStartErrorType::GetNonExistingParameterMonitoringDefinition);
			continue;
		}

		if (parameterMonitoringList.find(currentPMONId) != parameterMonitoringList.end()) {
			ErrorHandler::reportError(message, ErrorHandler::ExecutionStartErrorType::AddAlreadyExistingParameter);
			continue;
		}

		if (parameterMonitoringList.full()) {
			ErrorHandler::reportError(message, ErrorHandler::ExecutionStartErrorType::ParameterMonitoringListIsFull);
			continue;
		}

		switch (currentCheckType) {
			case PMON::CheckType::Limit: {
				PMONLimit lowLimit = message.read<PMONLimit>();
				EventDefinitionId belowLowLimitEventId = message.read<EventDefinitionId>();
				PMONLimit highLimit = message.read<PMONLimit>();
				EventDefinitionId aboveHighLimitEventId = message.read<EventDefinitionId>();
				if (highLimit <= lowLimit) {
					ErrorHandler::reportError(
					    message, ErrorHandler::ExecutionStartErrorType::HighLimitIsLowerThanLowLimit);
					continue;
				}
				PMONLimitCheck limitCheck(currentMonitoredParameterId, currentPMONRepetitionNumber,
				                          lowLimit, belowLowLimitEventId, highLimit, aboveHighLimitEventId);
				limitCheck.setCheckingStatus(PMON::Unchecked);
				limitCheck.setMonitoringEnabled(false);
				addPMONLimitCheck(currentPMONId, limitCheck);
				break;
			}
			case PMON::CheckType::ExpectedValue: {
				PMONBitMask mask = message.read<PMONBitMask>();
				PMONExpectedValue expectedValue = message.read<PMONExpectedValue>();
				EventDefinitionId unexpectedValueEvent = message.read<EventDefinitionId>();
				PMONExpectedValueCheck expectedValueCheck(currentMonitoredParameterId, currentPMONRepetitionNumber,
				                                          expectedValue, mask, unexpectedValueEvent);
				expectedValueCheck.setCheckingStatus(PMON::Unchecked);
				expectedValueCheck.setMonitoringEnabled(false);
				addPMONExpectedValueCheck(currentPMONId, expectedValueCheck);
				break;
			}
			case PMON::CheckType::Delta: {
				DeltaThreshold lowDeltaThreshold = message.read<DeltaThreshold>();
				EventDefinitionId belowLowThresholdEventId = message.read<EventDefinitionId>();
				DeltaThreshold highDeltaThreshold = message.read<DeltaThreshold>();
				EventDefinitionId aboveHighThresholdEventId = message.read<EventDefinitionId>();
				NumberOfConsecutiveDeltaChecks numberOfConsecutiveDeltaChecks = message.read<NumberOfConsecutiveDeltaChecks>();
				if (highDeltaThreshold <= lowDeltaThreshold) {
					ErrorHandler::reportError(
					    message, ErrorHandler::ExecutionStartErrorType::HighThresholdIsLowerThanLowThreshold);
					continue;
				}
				PMONDeltaCheck deltaCheck(currentMonitoredParameterId, currentPMONRepetitionNumber,
				                          numberOfConsecutiveDeltaChecks, lowDeltaThreshold, belowLowThresholdEventId, highDeltaThreshold, aboveHighThresholdEventId);
				deltaCheck.setCheckingStatus(PMON::Unchecked);
				deltaCheck.setMonitoringEnabled(false);
				addPMONDeltaCheck(currentPMONId, deltaCheck);
				break;
			}
		}
	}
}

void OnBoardMonitoringService::deleteParameterMonitoringDefinitions(Message& message) {
	message.assertTC(ServiceType, DeleteParameterMonitoringDefinitions);
	uint16_t numberOfIds = message.readUint16();
	for (uint16_t i = 0; i < numberOfIds; i++) {
		ParameterId currentPMONId = message.read<ParameterId>();

		if (parameterMonitoringList.find(currentPMONId) == parameterMonitoringList.end()) {
			ErrorHandler::reportError(message, ErrorHandler::InvalidRequestToDeleteParameterMonitoringDefinition);
			continue;
		}

		if (getPMONDefinition(currentPMONId).get().isMonitoringEnabled()) {
			ErrorHandler::reportError(message, ErrorHandler::InvalidRequestToDeleteParameterMonitoringDefinition);
			continue;
		}

		parameterMonitoringList.erase(currentPMONId);
	}
}

void OnBoardMonitoringService::modifyParameterMonitoringDefinitions(Message& message) {
	if (!message.assertTC(ServiceType, ModifyParameterMonitoringDefinitions)) {
		return;
	}

	uint16_t numberOfIds = message.readUint16();

	for (uint16_t i = 0; i < numberOfIds; i++) {
		ParameterId currentPMONId = message.read<ParameterId>();
		ParameterId currentMonitoredParameterId = message.read<ParameterId>();
		PMONRepetitionNumber currentPMONRepetitionNumber = message.read<PMONRepetitionNumber>();
		uint16_t currentCheckType = message.readEnum8();

		auto it = parameterMonitoringList.find(currentPMONId);

		if (it == parameterMonitoringList.end()) {
			ErrorHandler::reportError(
			    message, ErrorHandler::ExecutionStartErrorType::ModifyParameterNotInTheParameterMonitoringList);
			return;
		}

		if (getPMONDefinition(currentPMONId).get().getMonitoredParameterId() != currentMonitoredParameterId) {
			ErrorHandler::reportError(message, ErrorHandler::ExecutionStartErrorType::
			                                       DifferentParameterMonitoringDefinitionAndMonitoredParameter);
			return;
		}

		PMON& pmon = it->second.get();
		pmon.setRepetitionCounter(0);
		pmon.setRepetitionNumber(currentPMONRepetitionNumber);
		pmon.setCheckingStatus(PMON::Unchecked);

		switch (static_cast<PMON::CheckType>(currentCheckType)) {
			case PMON::CheckType::Limit: {
				PMONLimit lowLimit = message.read<PMONLimit>();
				EventDefinitionId belowLowLimitEventId = message.read<EventDefinitionId>();
				PMONLimit highLimit = message.read<PMONLimit>();
				EventDefinitionId aboveHighLimitEventId = message.read<EventDefinitionId>();

				if (highLimit <= lowLimit) {
					ErrorHandler::reportError(
					    message, ErrorHandler::ExecutionStartErrorType::HighLimitIsLowerThanLowLimit);
					continue;
				}

				auto& limitCheck = static_cast<PMONLimitCheck&>(pmon);
				limitCheck.setLowLimit(lowLimit);
				limitCheck.setBelowLowLimitEvent(belowLowLimitEventId);
				limitCheck.setHighLimit(highLimit);
				limitCheck.setAboveHighLimitEvent(aboveHighLimitEventId);
				break;
			}


			case PMON::CheckType::ExpectedValue: {
				PMONBitMask mask = message.read<PMONBitMask>();
				PMONExpectedValue expectedValue = message.read<PMONExpectedValue>();
				EventDefinitionId unexpectedValueEvent = message.read<EventDefinitionId>();

				auto& expectedValueCheck = static_cast<PMONExpectedValueCheck&>(pmon);
				expectedValueCheck.setMask(mask);
				expectedValueCheck.setExpectedValue(expectedValue);
				expectedValueCheck.setUnexpectedValueEvent(unexpectedValueEvent);
				break;
			}

			case PMON::CheckType::Delta: {
				DeltaThreshold lowDeltaThreshold = message.read<DeltaThreshold>();
				EventDefinitionId belowLowThresholdEventId = message.read<EventDefinitionId>();
				DeltaThreshold highDeltaThreshold = message.read<DeltaThreshold>();
				EventDefinitionId aboveHighThresholdEventId = message.read<EventDefinitionId>();
				NumberOfConsecutiveDeltaChecks numberOfConsecutiveDeltaChecks = message.read<NumberOfConsecutiveDeltaChecks>();

				if (highDeltaThreshold <= lowDeltaThreshold) {
					ErrorHandler::reportError(
					    message, ErrorHandler::ExecutionStartErrorType::HighThresholdIsLowerThanLowThreshold);
					continue;
				}

				auto& deltaCheck = static_cast<PMONDeltaCheck&>(pmon);
				deltaCheck.setNumberOfConsecutiveDeltaChecks(numberOfConsecutiveDeltaChecks);
				deltaCheck.setLowDeltaThreshold(lowDeltaThreshold);
				deltaCheck.setBelowLowThresholdEvent(belowLowThresholdEventId);
				deltaCheck.setHighDeltaThreshold(highDeltaThreshold);
				deltaCheck.setAboveHighThresholdEvent(aboveHighThresholdEventId);
				break;
			}
		}
	}
}

void OnBoardMonitoringService::reportParameterMonitoringDefinitions(Message& message) {
	if (!message.assertTC(ServiceType, ReportParameterMonitoringDefinitions)) {
		return;
	}
	Message pmonDefinitionReport(ServiceType, MessageType::ParameterMonitoringDefinitionReport, Message::TM, ApplicationId);
	pmonDefinitionReport.appendUint16(maximumTransitionReportingDelay);
	uint16_t numberOfIds = message.readUint16();

	uint16_t numberOfDefinitions = 0;
	for (uint16_t i = 0; i < numberOfIds; i++) {
		if (parameterMonitoringList.contains(message.read<ParameterId>())) {
			numberOfDefinitions++;
		}
	}
	pmonDefinitionReport.appendUint16(numberOfDefinitions);
	message.resetRead();
	message.skipBytes(sizeof(numberOfIds));

	for (uint16_t i = 0; i < numberOfIds; i++) {
		auto currentPMONId = message.read<ParameterId>();

		auto it = parameterMonitoringList.find(currentPMONId);
		if (it == parameterMonitoringList.end()) {
			ErrorHandler::reportError(message, ErrorHandler::ReportParameterNotInTheParameterMonitoringList);
			continue;
		}

		PMON& pmon = it->second.get();

		pmonDefinitionReport.append<ParameterId>(currentPMONId);
		pmonDefinitionReport.append<ParameterId>(pmon.getMonitoredParameterId());
		pmonDefinitionReport.appendBoolean(pmon.isMonitoringEnabled());
		pmonDefinitionReport.append<PMONRepetitionNumber>(pmon.getRepetitionNumber());

		auto checkTypeValue = pmon.getCheckType();
		pmonDefinitionReport.append<PMON::CheckType>(checkTypeValue);

		switch (pmon.getCheckType()) {
			case PMON::CheckType::Limit: {
				auto& limitCheck = static_cast<PMONLimitCheck&>(pmon);
				pmonDefinitionReport.append<PMONLimit>(limitCheck.getLowLimit());
				pmonDefinitionReport.append<EventDefinitionId>(limitCheck.getBelowLowLimitEvent());
				pmonDefinitionReport.append<PMONLimit>(limitCheck.getHighLimit());
				pmonDefinitionReport.append<EventDefinitionId>(limitCheck.getAboveHighLimitEvent());

				break;
			}
			case PMON::CheckType::ExpectedValue: {
				auto& expectedValueCheck = static_cast<PMONExpectedValueCheck&>(pmon);
				pmonDefinitionReport.append<PMONBitMask>(expectedValueCheck.getMask());
				pmonDefinitionReport.append<PMONExpectedValue>(expectedValueCheck.getExpectedValue());
				pmonDefinitionReport.append<EventDefinitionId>(expectedValueCheck.getUnexpectedValueEvent());

				break;
			}
			case PMON::CheckType::Delta: {
				auto& deltaCheck = static_cast<PMONDeltaCheck&>(pmon);
				pmonDefinitionReport.append<DeltaThreshold>(deltaCheck.getLowDeltaThreshold());
				pmonDefinitionReport.append<EventDefinitionId>(deltaCheck.getBelowLowThresholdEvent());
				pmonDefinitionReport.append<DeltaThreshold>(deltaCheck.getHighDeltaThreshold());
				pmonDefinitionReport.append<EventDefinitionId>(deltaCheck.getAboveHighThresholdEvent());
				pmonDefinitionReport.append<NumberOfConsecutiveDeltaChecks>(deltaCheck.getNumberOfConsecutiveDeltaChecks());

				break;
			}
		}
	}
	storeMessage(pmonDefinitionReport);
}

void OnBoardMonitoringService::enableParameterMonitoringFunction(const Message& message) {
	if (not message.assertTC(ServiceType, EnableParameterMonitoringFunctions)) {
		return;
	}

	parameterMonitoringFunctionStatus = true;
	// As per 6.12.3.5.1c of ECSS-E-ST-70-41C, each enabled parameter monitoring definition restarts its
	// monitoring from a clean state when the parameter monitoring function is enabled.
	for (auto& entry: parameterMonitoringList) {
		auto& pmon = entry.second.get();
		if (pmon.isMonitoringEnabled()) {
			pmon.setCheckingStatus(PMON::Unchecked);
			pmon.setRepetitionCounter(0);
		}
	}
}

void OnBoardMonitoringService::disableParameterMonitoringFunction(const Message& message) {
	if (not message.assertTC(ServiceType, DisableParameterMonitoringFunctions)) {
		return;
	}
	parameterMonitoringFunctionStatus = false;
}

void OnBoardMonitoringService::reportOutOfLimits(const Message& message) {
	if (not message.assertTC(ServiceType, ReportOutOfLimits)) {
		return;
	}
	// TODO(#334): Generate the TM[12,11] out-of-limits report, whose contents are defined by requirement
	// 6.12.3.12 of ECSS-E-ST-70-41C, from the transitions recorded in the check transition list of each
	// parameter monitoring definition.
}

void OnBoardMonitoringService::reportStatusOfParameterMonitoringDefinition(const Message& message) {
	if (not message.assertTC(ServiceType, ReportStatusOfParameterMonitoringDefinition)) {
		return;
	}
	// As per 6.12.3.11c of ECSS-E-ST-70-41C, each notification contains the identifier of the parameter
	// monitoring definition and its PMON status (enabled/disabled).
	Message pmonStatusReport{ServiceType, MessageType::ParameterMonitoringDefinitionStatusReport, Message::TM, ApplicationId};
	pmonStatusReport.appendUint16(parameterMonitoringList.size());
	for (const auto& pmon: parameterMonitoringList) {
		pmonStatusReport.append<ParameterId>(pmon.first);
		pmonStatusReport.appendBoolean(pmon.second.get().isMonitoringEnabled());
	}
	storeMessage(pmonStatusReport);
}

void OnBoardMonitoringService::checkAll() const {
	// As per 6.12.3.5.1e and 6.12.3.5.2e of ECSS-E-ST-70-41C, the parameter monitoring process only runs
	// while the parameter monitoring function is enabled.
	if (not parameterMonitoringFunctionStatus) {
		return;
	}
	for (const auto& entry: parameterMonitoringList) {
		auto& pmon = entry.second.get();
		if (pmon.isMonitoringEnabled()) {
			pmon.performCheck();
		}
	}
}

void OnBoardMonitoringService::execute(Message& message) {
	switch (message.messageType) {
		case EnableParameterMonitoringDefinitions:
			enableParameterMonitoringDefinitions(message);
			break;
		case DisableParameterMonitoringDefinitions:
			disableParameterMonitoringDefinitions(message);
			break;
		case ChangeMaximumTransitionReportingDelay:
			changeMaximumTransitionReportingDelay(message);
			break;
		case DeleteAllParameterMonitoringDefinitions:
			deleteAllParameterMonitoringDefinitions(message);
			break;
		case AddParameterMonitoringDefinitions:
			addParameterMonitoringDefinitions(message);
			break;
		case DeleteParameterMonitoringDefinitions:
			deleteParameterMonitoringDefinitions(message);
			break;
		case ModifyParameterMonitoringDefinitions:
			modifyParameterMonitoringDefinitions(message);
			break;
		case ReportParameterMonitoringDefinitions:
			reportParameterMonitoringDefinitions(message);
			break;
		case ReportOutOfLimits:
			reportOutOfLimits(message);
			break;
		case ReportStatusOfParameterMonitoringDefinition:
			reportStatusOfParameterMonitoringDefinition(message);
			break;
		case EnableParameterMonitoringFunctions:
			enableParameterMonitoringFunction(message);
			break;
		case DisableParameterMonitoringFunctions:
			disableParameterMonitoringFunction(message);
			break;
		default:
			ErrorHandler::reportInternalError(ErrorHandler::OtherMessageType);
	}
}

#endif
