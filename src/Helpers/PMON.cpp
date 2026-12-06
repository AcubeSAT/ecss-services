#include "Helpers/PMON.hpp"
#include "ServicePool.hpp"
#include "Services/EventReportService.hpp"
#include "etl/to_string.h"

PMON::PMON(ParameterId monitoredParameterId, PMONRepetitionNumber repetitionNumber, CheckType checkType)
    : monitoredParameter(Services.parameterManagement.getParameter(monitoredParameterId).value()),
      monitoredParameterId(monitoredParameterId),
      repetitionNumber(repetitionNumber),
      checkType(checkType) {
	if (!Services.parameterManagement.getParameter(monitoredParameterId)) {
		ErrorHandler::reportInternalError(ErrorHandler::InvalidParameterId);
	}
}

void PMON::updateAfterCheck(const CheckingStatus newCheckingStatus, const double value) {
	if (nextCheckingStatus == newCheckingStatus) {
		repetitionCounter++;
	} else {
		repetitionCounter = 1;
		nextCheckingStatus = newCheckingStatus;
	}
	if (repetitionCounter == 1) {
		firstSampleTime = TimeGetter::getCurrentTimeDefaultCUC();
	}

	if (repetitionCounter < repetitionNumber || currentCheckingStatus == nextCheckingStatus) {
		return;
	}
	const PMONTransition transition{currentCheckingStatus, nextCheckingStatus, firstSampleTime, value};
	if (checkTransitions.full()) {
		ErrorHandler::reportInternalError(ErrorHandler::PMONCheckTransitionsFull);
	} else {
		checkTransitions.push_back(transition);
	}
	currentCheckingStatus = nextCheckingStatus;

	#ifdef SERVICE_EVENTREPORT
	// 6.12.3.6.3d(b) of ECSS-E-ST-70-41C
	const EventDefinitionId eventID = getEventDefinitionForStatus(nextCheckingStatus).value_or(NoEventDefinitionId);
	if (eventID != NoEventDefinitionId) {
		Services.eventReport.raiseEvent(eventID, transitionEventData(monitoredParameterId, transition));
	}
	#endif

	#ifdef SERVICE_ONBOARDMONITORING
	Services.onBoardMonitoringService.reportCheckTransitionsIfFull();
	#endif
}

String<ECSSEventDataAuxiliaryMaxSize> PMON::transitionEventData(ParameterId parameterId, const PMONTransition& transition) {
	String<ECSSEventDataAuxiliaryMaxSize> eventData("ID ");
	etl::to_string(parameterId, eventData, true);
	eventData.append(" from ");
	etl::to_string(static_cast<uint16_t>(transition.previousStatus), eventData, true);
	eventData.append(" to ");
	etl::to_string(static_cast<uint16_t>(transition.currentStatus), eventData, true);
	return eventData;
}
