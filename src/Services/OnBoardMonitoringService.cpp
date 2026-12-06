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
	message.assertTC(ServiceType, DeleteParameterMonitoringDefinitions);
	uint16_t numberOfIds = message.readUint16();
	for (uint16_t i = 0; i < numberOfIds; i++) {
		PMONDefinitionId currentPMONId = message.read<PMONDefinitionId>();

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
		pmonStatusReport.append<PMONDefinitionId>(pmon.first);
		pmonStatusReport.appendBoolean(pmon.second.get().isMonitoringEnabled());
	}
	handleMessage(pmonStatusReport);
}

void OnBoardMonitoringService::checkAll() const {
	// As per 6.12.3.6.3a of ECSS-E-ST-70-41C, the parameter monitoring process only runs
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
