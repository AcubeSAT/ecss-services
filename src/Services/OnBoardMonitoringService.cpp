#include "ECSS_Configuration.hpp"
#ifdef SERVICE_ONBOARDMONITORING
#include <numeric>
#include "Message.hpp"
#include "ServicePool.hpp"
#include "Services/OnBoardMonitoringService.hpp"

void OnBoardMonitoringService::enableParameterMonitoringDefinitions(Message& message) {
	if (!message.assertTC(ServiceType, EnableParameterMonitoringDefinitions)) {
		return;
	}

	uint16_t const numberOfPMONDefinitions = message.readUint16();
	for (uint16_t i = 0; i < numberOfPMONDefinitions; i++) {
		const PMONDefinitionId currentId = message.read<PMONDefinitionId>();
		auto definition = parameterMonitoringList.find(currentId);
		if (definition == parameterMonitoringList.end()) {
			ErrorHandler::reportError(
			    message, ErrorHandler::ExecutionStartErrorType::GetNonExistingParameterMonitoringDefinition);
			continue;
		}
		// As per 6.12.3.6.1g of ECSS-E-ST-70-41C, enabling a definition resets its repetition counter,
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
		const PMONDefinitionId currentId = message.read<PMONDefinitionId>();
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

bool OnBoardMonitoringService::canReadCriteria(const Message& message, PMON::CheckType checkType) {
	uint16_t criteriaSize = 0;
	switch (checkType) {
		case PMON::CheckType::Limit:
			criteriaSize = 2 * (sizeof(PMONLimit) + sizeof(EventDefinitionId));
			break;
		case PMON::CheckType::ExpectedValue:
			criteriaSize = sizeof(PMONBitMask) + sizeof(PMONExpectedValue) + sizeof(EventDefinitionId);
			break;
		case PMON::CheckType::Delta:
			criteriaSize = 2 * (sizeof(DeltaThreshold) + sizeof(EventDefinitionId)) + sizeof(NumberOfConsecutiveDeltaChecks);
			break;
		default:
			ErrorHandler::reportError(message, ErrorHandler::ExecutionStartErrorType::PMONCheckTypeInvalid);
			return false;
	}
	return ErrorHandler::assertRequest(message.readPosition + criteriaSize <= message.dataSize, message, ErrorHandler::MessageTooShort);
}

etl::optional<OnBoardMonitoringService::InstructionHeader> OnBoardMonitoringService::readInstructionHeader(Message& message) {
	if (not ErrorHandler::assertRequest(message.readPosition + InstructionHeaderSize <= message.dataSize, message, ErrorHandler::MessageTooShort)) {
		return {};
	}

	InstructionHeader header{};
	header.PMONId = message.read<PMONDefinitionId>();
	header.monitoredParameterId = message.read<ParameterId>();
	header.repetitionNumber = message.read<PMONRepetitionNumber>();
	header.checkType = message.read<PMON::CheckType>();
	if (not canReadCriteria(message, header.checkType)) {
		return {};
	}
	return header;
}

bool OnBoardMonitoringService::canAddDefinition(const Message& message, PMONDefinitionId PMONId, ParameterId monitoredParameterId) const {
	if (parameterMonitoringList.full()) {
		ErrorHandler::reportError(message, ErrorHandler::ExecutionStartErrorType::ParameterMonitoringListIsFull);
		return false;
	}
	if (parameterMonitoringList.contains(PMONId)) {
		ErrorHandler::reportError(message, ErrorHandler::ExecutionStartErrorType::AddAlreadyExistingParameter);
		return false;
	}
	if (!Services.parameterManagement.parameterExists(monitoredParameterId)) {
		ErrorHandler::reportError(message, ErrorHandler::ExecutionStartErrorType::GetNonExistingParameterMonitoringDefinition);
		return false;
	}
	return true;
}

void OnBoardMonitoringService::addParameterMonitoringDefinitions(Message& message) {
	if (!message.assertTC(ServiceType, AddParameterMonitoringDefinitions)) {
		return;
	}

	uint16_t numberOfIds = message.readUint16();

	for (uint16_t i = 0; i < numberOfIds; i++) {
		const auto header = readInstructionHeader(message);
		if (not header) {
			return;
		}
		const bool canBeAdded = canAddDefinition(message, header->PMONId, header->monitoredParameterId);

		switch (header->checkType) {
			case PMON::CheckType::Limit: {
				PMONLimit lowLimit = message.read<PMONLimit>();
				EventDefinitionId belowLowLimitEventId = message.read<EventDefinitionId>();
				PMONLimit highLimit = message.read<PMONLimit>();
				EventDefinitionId aboveHighLimitEventId = message.read<EventDefinitionId>();
				if (not canBeAdded) {
					continue;
				}
				if (highLimit <= lowLimit) {
					ErrorHandler::reportError(
					    message, ErrorHandler::ExecutionStartErrorType::HighLimitIsLowerThanLowLimit);
					continue;
				}
				PMONLimitCheck limitCheck(header->monitoredParameterId, header->repetitionNumber,
				                          lowLimit, belowLowLimitEventId, highLimit, aboveHighLimitEventId);
				limitCheck.setCheckingStatus(PMON::Unchecked);
				limitCheck.setMonitoringEnabled(false);
				addPMONLimitCheck(header->PMONId, limitCheck);
				break;
			}
			case PMON::CheckType::ExpectedValue: {
				PMONBitMask mask = message.read<PMONBitMask>();
				PMONExpectedValue expectedValue = message.read<PMONExpectedValue>();
				EventDefinitionId unexpectedValueEvent = message.read<EventDefinitionId>();
				if (not canBeAdded) {
					continue;
				}
				PMONExpectedValueCheck expectedValueCheck(header->monitoredParameterId, header->repetitionNumber,
				                                          expectedValue, mask, unexpectedValueEvent);
				expectedValueCheck.setCheckingStatus(PMON::Unchecked);
				expectedValueCheck.setMonitoringEnabled(false);
				addPMONExpectedValueCheck(header->PMONId, expectedValueCheck);
				break;
			}
			case PMON::CheckType::Delta: {
				DeltaThreshold lowDeltaThreshold = message.read<DeltaThreshold>();
				EventDefinitionId belowLowThresholdEventId = message.read<EventDefinitionId>();
				DeltaThreshold highDeltaThreshold = message.read<DeltaThreshold>();
				EventDefinitionId aboveHighThresholdEventId = message.read<EventDefinitionId>();
				NumberOfConsecutiveDeltaChecks numberOfConsecutiveDeltaChecks = message.read<NumberOfConsecutiveDeltaChecks>();
				if (not canBeAdded) {
					continue;
				}
				if (highDeltaThreshold <= lowDeltaThreshold) {
					ErrorHandler::reportError(
					    message, ErrorHandler::ExecutionStartErrorType::HighThresholdIsLowerThanLowThreshold);
					continue;
				}
				PMONDeltaCheck deltaCheck(header->monitoredParameterId, header->repetitionNumber,
				                          numberOfConsecutiveDeltaChecks, lowDeltaThreshold, belowLowThresholdEventId, highDeltaThreshold, aboveHighThresholdEventId);
				deltaCheck.setCheckingStatus(PMON::Unchecked);
				deltaCheck.setMonitoringEnabled(false);
				addPMONDeltaCheck(header->PMONId, deltaCheck);
				break;
			}
			default:
				return;
		}
	}
}

void OnBoardMonitoringService::deleteParameterMonitoringDefinitions(Message& message) {
	if (!message.assertTC(ServiceType, DeleteParameterMonitoringDefinitions)) {
		return;
	}
	uint16_t numberOfIds = message.readUint16();
	for (uint16_t i = 0; i < numberOfIds; i++) {
		PMONDefinitionId currentPMONId = message.read<PMONDefinitionId>();

		const auto definition = parameterMonitoringList.find(currentPMONId);
		if (definition == parameterMonitoringList.end() or definition->second.get().isMonitoringEnabled()) {
			ErrorHandler::reportError(message, ErrorHandler::InvalidRequestToDeleteParameterMonitoringDefinition);
			continue;
		}

		reportCheckTransitionsBeforeChange(definition->second.get());
		parameterMonitoringList.erase(definition);
	}
}

etl::optional<etl::reference_wrapper<PMON>> OnBoardMonitoringService::findDefinitionToModify(const Message& message, PMONDefinitionId PMONId, ParameterId monitoredParameterId, PMON::CheckType checkType) const {
	const auto definition = parameterMonitoringList.find(PMONId);
	if (definition == parameterMonitoringList.end()) {
		ErrorHandler::reportError(message, ErrorHandler::ExecutionStartErrorType::ModifyParameterNotInTheParameterMonitoringList);
		return {};
	}
	if (definition->second.get().getMonitoredParameterId() != monitoredParameterId) {
		ErrorHandler::reportError(message, ErrorHandler::ExecutionStartErrorType::DifferentParameterMonitoringDefinitionAndMonitoredParameter);
		return {};
	}
	if (definition->second.get().getCheckType() != checkType) {
		ErrorHandler::reportError(message, ErrorHandler::ExecutionStartErrorType::DifferentParameterMonitoringDefinitionAndCheckType);
		return {};
	}
	return definition->second;
}

void OnBoardMonitoringService::modifyParameterMonitoringDefinitions(Message& message) {
	if (!message.assertTC(ServiceType, ModifyParameterMonitoringDefinitions)) {
		return;
	}

	uint16_t numberOfIds = message.readUint16();

	for (uint16_t i = 0; i < numberOfIds; i++) {
		const auto header = readInstructionHeader(message);
		if (not header) {
			return;
		}
		const auto definition = findDefinitionToModify(message, header->PMONId, header->monitoredParameterId, header->checkType);

		switch (header->checkType) {
			case PMON::CheckType::Limit: {
				PMONLimit lowLimit = message.read<PMONLimit>();
				EventDefinitionId belowLowLimitEventId = message.read<EventDefinitionId>();
				PMONLimit highLimit = message.read<PMONLimit>();
				EventDefinitionId aboveHighLimitEventId = message.read<EventDefinitionId>();

				if (not definition) {
					continue;
				}

				if (highLimit <= lowLimit) {
					ErrorHandler::reportError(
					    message, ErrorHandler::ExecutionStartErrorType::HighLimitIsLowerThanLowLimit);
					continue;
				}

				reportCheckTransitionsBeforeChange(definition->get());
				auto& limitCheck = static_cast<PMONLimitCheck&>(definition->get());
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

				if (not definition) {
					continue;
				}

				reportCheckTransitionsBeforeChange(definition->get());
				auto& expectedValueCheck = static_cast<PMONExpectedValueCheck&>(definition->get());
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

				if (not definition) {
					continue;
				}

				if (highDeltaThreshold <= lowDeltaThreshold) {
					ErrorHandler::reportError(
					    message, ErrorHandler::ExecutionStartErrorType::HighThresholdIsLowerThanLowThreshold);
					continue;
				}

				reportCheckTransitionsBeforeChange(definition->get());
				auto& deltaCheck = static_cast<PMONDeltaCheck&>(definition->get());
				deltaCheck.setNumberOfConsecutiveDeltaChecks(numberOfConsecutiveDeltaChecks);
				deltaCheck.setLowDeltaThreshold(lowDeltaThreshold);
				deltaCheck.setBelowLowThresholdEvent(belowLowThresholdEventId);
				deltaCheck.setHighDeltaThreshold(highDeltaThreshold);
				deltaCheck.setAboveHighThresholdEvent(aboveHighThresholdEventId);
				break;
			}

			default:
				return;
		}

		PMON& pmon = definition->get();
		pmon.setRepetitionCounter(0);
		pmon.setRepetitionNumber(header->repetitionNumber);
		pmon.setCheckingStatus(PMON::Unchecked);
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
		if (parameterMonitoringList.contains(message.read<PMONDefinitionId>())) {
			numberOfDefinitions++;
		}
	}
	pmonDefinitionReport.appendUint16(numberOfDefinitions);
	message.resetRead();
	message.skipBytes(sizeof(numberOfIds));

	for (uint16_t i = 0; i < numberOfIds; i++) {
		auto currentPMONId = message.read<PMONDefinitionId>();

		auto it = parameterMonitoringList.find(currentPMONId);
		if (it == parameterMonitoringList.end()) {
			ErrorHandler::reportError(message, ErrorHandler::ReportParameterNotInTheParameterMonitoringList);
			continue;
		}

		PMON& pmon = it->second.get();

		pmonDefinitionReport.append<PMONDefinitionId>(currentPMONId);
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
	handleMessage(pmonDefinitionReport);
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
	Message outOfLimitsReport(ServiceType, MessageType::OutOfLimitsReport, Message::TM, ApplicationId);
	outOfLimitsReport.appendUint16(countOutOfLimitsTransitions());
	for (const auto& definition: parameterMonitoringList) {
		const PMON& pmon = definition.second.get();
		for (const auto& transition: pmon.getCheckTransitions()) {
			if (PMON::isOutOfLimits(transition.currentStatus)) {
				appendCheckTransitionNotification(outOfLimitsReport, definition.first, pmon, transition);
			}
		}
	}
	handleMessage(outOfLimitsReport);
}

uint16_t OnBoardMonitoringService::countCheckTransitions() const {
	return std::accumulate(parameterMonitoringList.begin(), parameterMonitoringList.end(), uint16_t{0},
	                       [](uint16_t count, const auto& definition) {
		                       return static_cast<uint16_t>(count + definition.second.get().getCheckTransitions().size());
	                       });
}

uint16_t OnBoardMonitoringService::countOutOfLimitsTransitions() const {
	return std::accumulate(parameterMonitoringList.begin(), parameterMonitoringList.end(), uint16_t{0},
	                       [](uint16_t count, const auto& definition) {
		                       const auto transitions = definition.second.get().getCheckTransitions();
		                       const auto outOfLimitsTransitions = std::count_if(transitions.begin(), transitions.end(), [](const auto& transition) {
			                       return PMON::isOutOfLimits(transition.currentStatus);
		                       });
		                       return static_cast<uint16_t>(count + outOfLimitsTransitions);
	                       });
}

void OnBoardMonitoringService::appendCheckTransitionNotification(Message& report, PMONDefinitionId PMONId, const PMON& pmon,
                                                                 const PMON::PMONTransition& transition) {
	report.append<PMONDefinitionId>(PMONId);
	report.append<ParameterId>(pmon.getMonitoredParameterId());
	report.append<PMON::CheckType>(pmon.getCheckType());
	switch (pmon.getCheckType()) {
		case PMON::CheckType::ExpectedValue: {
			const auto& expectedValueCheck = static_cast<const PMONExpectedValueCheck&>(pmon);
			report.append<PMONBitMask>(expectedValueCheck.getMask());
			report.appendDouble(transition.value);
			report.append<PMONExpectedValue>(expectedValueCheck.getLimitCrossed(transition));
			break;
		}
		case PMON::CheckType::Limit: {
			const auto& limitCheck = static_cast<const PMONLimitCheck&>(pmon);
			report.appendDouble(transition.value);
			report.append<PMONLimit>(limitCheck.getLimitCrossed(transition));
			break;
		}
		case PMON::CheckType::Delta: {
			const auto& deltaCheck = static_cast<const PMONDeltaCheck&>(pmon);
			report.appendDouble(transition.value);
			report.append<DeltaThreshold>(deltaCheck.getLimitCrossed(transition));
			break;
		}
		default:
			ErrorHandler::reportInternalError(ErrorHandler::UnknownCheckType);
			break;
	}
	report.append<PMON::CheckingStatus>(transition.previousStatus);
	report.append<PMON::CheckingStatus>(transition.currentStatus);
	report.append<Time::DefaultCUC>(transition.time);
}

void OnBoardMonitoringService::reportCheckTransitions() {
	Message checkTransitionReport(ServiceType, MessageType::CheckTransitionReport, Message::TM, ApplicationId);
	checkTransitionReport.appendUint16(countCheckTransitions());
	for (const auto& definition: parameterMonitoringList) {
		PMON& pmon = definition.second.get();
		for (const auto& transition: pmon.getCheckTransitions()) {
			appendCheckTransitionNotification(checkTransitionReport, definition.first, pmon, transition);
		}
		pmon.clearCheckTransitions();
	}
	intervalsSinceFirstTransition = 0;
	handleMessage(checkTransitionReport);
}

void OnBoardMonitoringService::reportCheckTransitionsBeforeChange(const PMON& pmon) {
	if (not pmon.getCheckTransitions().empty()) {
		reportCheckTransitions();
	}
}

void OnBoardMonitoringService::reportCheckTransitionsIfFull() {
	if (countCheckTransitions() >= CheckTransitionListSize) {
		reportCheckTransitions();
	}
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
		pmonStatusReport.append<PMONDefinitionId>(pmon.first);
		pmonStatusReport.appendBoolean(pmon.second.get().isMonitoringEnabled());
	}
	handleMessage(pmonStatusReport);
}

void OnBoardMonitoringService::checkAll() {
	auto definition = parameterMonitoringList.begin();
	while (parameterMonitoringFunctionStatus and definition != parameterMonitoringList.end()) {
		const auto id = definition->first;
		auto& pmon = definition->second.get();
		if (pmon.isMonitoringEnabled()) {
			pmon.performCheck();
		}
		definition = parameterMonitoringList.upper_bound(id);
	}

	if (countCheckTransitions() == 0) {
		intervalsSinceFirstTransition = 0;
	} else if (intervalsSinceFirstTransition >= maximumTransitionReportingDelay) {
		reportCheckTransitions();
	} else {
		intervalsSinceFirstTransition++;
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
