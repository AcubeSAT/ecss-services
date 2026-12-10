#include "ECSS_Configuration.hpp"
#ifdef SERVICE_TIMESCHEDULING

#include "Services/TimeBasedSchedulingService.hpp"
#include "etl/vector.h"

TimeBasedSchedulingService::TimeBasedSchedulingService() {
	serviceType = TimeBasedSchedulingService::ServiceType;
}

Time::DefaultCUC TimeBasedSchedulingService::executeScheduledActivity(const Time::DefaultCUC& currentTime) {
	while ((!scheduledActivities.empty()) && currentTime >= scheduledActivities.front().requestReleaseTime) {
		Message request = scheduledActivities.front().request;
		scheduledActivities.pop_front();
		if (executionFunctionStatus) {
			MessageParser::execute(request);
		}
	}

	if (!scheduledActivities.empty()) {
		return scheduledActivities.front().requestReleaseTime;
	}
	return Time::DefaultCUC::max();
}

void TimeBasedSchedulingService::enableScheduleExecution(const Message& request) {
	if (!request.assertTC(ServiceType, MessageType::EnableTimeBasedScheduleExecutionFunction)) {
		return;
	}
	executionFunctionStatus = true;
}

void TimeBasedSchedulingService::disableScheduleExecution(const Message& request) {
	if (!request.assertTC(ServiceType, MessageType::DisableTimeBasedScheduleExecutionFunction)) {
		return;
	}
	executionFunctionStatus = false;
}

void TimeBasedSchedulingService::resetSchedule(const Message& request) {
	if (!request.assertTC(ServiceType, MessageType::ResetTimeBasedSchedule)) {
		return;
	}
	executionFunctionStatus = false;
	scheduledActivities.clear();
	// todo (#264): Add resetting for sub-schedules and groups, if defined
}

void TimeBasedSchedulingService::insertActivities(Message& request) {
	if (!request.assertTC(ServiceType, MessageType::InsertActivities)) {
		return;
	}

	// todo (#228): Get the sub-schedule ID if they are implemented
	uint16_t iterationCount = request.readUint16();
	while (iterationCount-- != 0) {
		// todo (#229): Get the group ID first, if groups are used
		const auto RequestSize = findRequestSize(request);
		if (not RequestSize) {
			break;
		}
		const Time::DefaultCUC currentTime(TimeGetter::getCurrentTimeDefaultCUC());
		const Time::DefaultCUC releaseTime(request.readDefaultCUCTimeStamp());
		const uint8_t* const RequestData = request.data.data() + request.readPosition;
		request.skipBytes(*RequestSize);

		if (request.applicationId != ApplicationId) {
			ErrorHandler::reportError(request, ErrorHandler::ActivityForOtherApplicationProcess);
			continue;
		}
		if (scheduledActivities.full()) {
			ErrorHandler::reportError(request, ErrorHandler::TimeBasedScheduleIsFull);
			continue;
		}
		if (releaseTime < (currentTime + ECSSTimeMarginForActivation)) {
			ErrorHandler::reportError(request, ErrorHandler::ReleaseTimeTooEarly);
			continue;
		}
		if (*RequestSize > MaxRequestSize) {
			ErrorHandler::reportError(request, ErrorHandler::ScheduledRequestTooLarge);
			continue;
		}
		ScheduledActivity newActivity{MessageParser::parseNested(etl::span<const uint8_t>(RequestData, *RequestSize)), {}, releaseTime};
		if (newActivity.request.packetType != Message::TC) {
			ErrorHandler::reportError(request, ErrorHandler::InvalidScheduledRequest);
			continue;
		}
		if (newActivity.request.applicationId != ApplicationId) {
			ErrorHandler::reportError(request, ErrorHandler::ActivityForOtherApplicationProcess);
			continue;
		}

		newActivity.requestID.sourceID = newActivity.request.sourceId;
		newActivity.requestID.applicationID = newActivity.request.applicationId;
		newActivity.requestID.sequenceCount = newActivity.request.packetSequenceCount;

		scheduledActivities.push_back(newActivity);
	}
	scheduledActivities.sort();
	notifyNewActivityAddition();
}

etl::optional<uint16_t> TimeBasedSchedulingService::findRequestSize(const Message& request) {
	const uint32_t RequestPosition = request.readPosition + ReleaseTimeSize;
	if (not ErrorHandler::assertRequest((RequestPosition + CCSDSPrimaryHeaderSize) <= request.dataSize, request, ErrorHandler::MessageTooShort)) {
		return {};
	}
	const uint32_t RequestSize = MessageParser::readPacketSize(etl::span<const uint8_t>(request.data.data() + RequestPosition, CCSDSPrimaryHeaderSize));
	if (not ErrorHandler::assertRequest((RequestPosition + RequestSize) <= request.dataSize, request, ErrorHandler::MessageTooShort)) {
		return {};
	}
	return static_cast<uint16_t>(RequestSize);
}

void TimeBasedSchedulingService::timeShiftAllActivities(Message& request) {
	if (!request.assertTC(ServiceType, MessageType::TimeShiftALlScheduledActivities)) {
		return;
	}

	const Time::DefaultCUC current_time(TimeGetter::getCurrentTimeDefaultCUC());

	// todo (#267): Define what the time format is going to be
	const Time::RelativeTime relativeOffset = request.readRelativeTime();
	if (scheduledActivities.empty()) {
		return;
	}
	if ((scheduledActivities.front().requestReleaseTime + std::chrono::seconds(relativeOffset)) < (current_time + ECSSTimeMarginForActivation)) {
		ErrorHandler::reportError(request, ErrorHandler::SubServiceExecutionStartError);
		return;
	}
	for (auto& activity: scheduledActivities) {
		activity.requestReleaseTime += std::chrono::seconds(relativeOffset);
	}
}

void TimeBasedSchedulingService::timeShiftActivitiesByID(Message& request) {
	if (!request.assertTC(ServiceType, MessageType::TimeShiftActivitiesById)) {
		return;
	}

	const Time::DefaultCUC current_time(TimeGetter::getCurrentTimeDefaultCUC());

	auto relativeOffset = std::chrono::seconds(request.readRelativeTime());
	etl::vector<ScheduledActivity*, ECSSMaxNumberOfTimeSchedActivities> activitiesToShift;
	uint16_t iterationCount = request.readUint16();
	while (iterationCount-- != 0) {
		RequestID receivedRequestID;
		receivedRequestID.sourceID = request.read<ApplicationProcessUserId>();
		receivedRequestID.applicationID = request.read<ApplicationProcessId>();
		receivedRequestID.sequenceCount = request.read<SequenceCount>();

		auto requestIDMatch = etl::find_if_not(scheduledActivities.begin(), scheduledActivities.end(),
		                                       [&receivedRequestID](ScheduledActivity const& currentElement) {
			                                       return receivedRequestID != currentElement.requestID;
		                                       });

		if (requestIDMatch == scheduledActivities.end()) {
			ErrorHandler::reportError(request, ErrorHandler::InstructionExecutionStartError);
		} else if (etl::find(activitiesToShift.begin(), activitiesToShift.end(), &*requestIDMatch) == activitiesToShift.end()) {
			activitiesToShift.push_back(&*requestIDMatch);
		}
	}

	if (etl::any_of(activitiesToShift.begin(), activitiesToShift.end(), [&](const ScheduledActivity* activity) {
		    return (activity->requestReleaseTime + relativeOffset) < (current_time + ECSSTimeMarginForActivation);
	    })) {
		ErrorHandler::reportError(request, ErrorHandler::SubServiceExecutionStartError);
		return;
	}
	for (auto* activity: activitiesToShift) {
		activity->requestReleaseTime += relativeOffset;
	}
	scheduledActivities.sort();
}

void TimeBasedSchedulingService::deleteActivitiesByID(Message& request) {
	if (!request.assertTC(ServiceType, MessageType::DeleteActivitiesById)) {
		return;
	}

	uint16_t iterationCount = request.readUint16();
	while (iterationCount-- != 0) {
		RequestID receivedRequestID;
		receivedRequestID.sourceID = request.read<ApplicationProcessUserId>();
		receivedRequestID.applicationID = request.read<ApplicationProcessId>();
		receivedRequestID.sequenceCount = request.read<SequenceCount>();

		const auto requestIDMatch = etl::find_if_not(scheduledActivities.begin(), scheduledActivities.end(),
		                                             [&receivedRequestID](ScheduledActivity const& currentElement) {
			                                             return receivedRequestID != currentElement.requestID;
		                                             });

		if (requestIDMatch != scheduledActivities.end()) {
			scheduledActivities.erase(requestIDMatch);
		} else {
			ErrorHandler::reportError(request, ErrorHandler::InstructionExecutionStartError);
		}
	}
}

void TimeBasedSchedulingService::detailReportAllActivities(const Message& request) {
	if (!request.assertTC(ServiceType, MessageType::DetailReportAllScheduledActivities)) {
		return;
	}

	timeBasedScheduleDetailReport(ScheduledActivityReferences(scheduledActivities.begin(), scheduledActivities.end()));
}

void TimeBasedSchedulingService::timeBasedScheduleDetailReport(const ScheduledActivityReferences& listOfActivities) {
	// todo (#228): (#229) append sub-schedule and group ID if they are defined
	Message report = createTM(TimeBasedSchedulingService::MessageType::TimeBasedScheduleReportById);
	report.appendUint16(static_cast<uint16_t>(listOfActivities.size()));

	for (const auto& activity: listOfActivities) {
		report.appendDefaultCUCTimeStamp(activity.requestReleaseTime); // todo (#267): Replace with the time parser
		report.appendString(MessageParser::compose(activity.request));
	}
	handleMessage(report);
}

void TimeBasedSchedulingService::detailReportActivitiesByID(Message& request) {
	if (!request.assertTC(ServiceType, MessageType::DetailReportActivitiesById)) {
		return;
	}

	ScheduledActivityReferences matchedActivities;

	uint16_t iterationCount = request.readUint16();
	while (iterationCount-- != 0) {
		RequestID receivedRequestID;
		receivedRequestID.sourceID = request.read<ApplicationProcessUserId>();
		receivedRequestID.applicationID = request.read<ApplicationProcessId>();
		receivedRequestID.sequenceCount = request.read<SequenceCount>();

		if (matchedActivities.full()) {
			ErrorHandler::reportError(request, ErrorHandler::TimeBasedScheduleReportIsFull);
			continue;
		}

		const auto requestIDMatch = etl::find_if_not(scheduledActivities.begin(), scheduledActivities.end(),
		                                             [&receivedRequestID](ScheduledActivity const& currentElement) {
			                                             return receivedRequestID != currentElement.requestID;
		                                             });

		if (requestIDMatch != scheduledActivities.end()) {
			matchedActivities.insert(*requestIDMatch);
		} else {
			ErrorHandler::reportError(request, ErrorHandler::InstructionExecutionStartError);
		}
	}

	timeBasedScheduleDetailReport(matchedActivities);
}

void TimeBasedSchedulingService::summaryReportActivitiesByID(Message& request) {
	if (!request.assertTC(ServiceType, MessageType::ActivitiesSummaryReportById)) {
		return;
	}

	ScheduledActivityReferences matchedActivities;

	uint16_t iterationCount = request.readUint16();
	while (iterationCount-- != 0) {
		RequestID receivedRequestID;
		receivedRequestID.sourceID = request.read<ApplicationProcessUserId>();
		receivedRequestID.applicationID = request.read<ApplicationProcessId>();
		receivedRequestID.sequenceCount = request.read<SequenceCount>();

		if (matchedActivities.full()) {
			ErrorHandler::reportError(request, ErrorHandler::TimeBasedScheduleReportIsFull);
			continue;
		}

		auto requestIDMatch = etl::find_if_not(scheduledActivities.begin(), scheduledActivities.end(),
		                                       [&receivedRequestID](ScheduledActivity const& currentElement) {
			                                       return receivedRequestID != currentElement.requestID;
		                                       });

		if (requestIDMatch != scheduledActivities.end()) {
			matchedActivities.insert(*requestIDMatch);
		} else {
			ErrorHandler::reportError(request, ErrorHandler::InstructionExecutionStartError);
		}
	}

	timeBasedScheduleSummaryReport(matchedActivities);
}

void TimeBasedSchedulingService::timeBasedScheduleSummaryReport(const ScheduledActivityReferences& listOfActivities) {
	Message report = createTM(TimeBasedSchedulingService::MessageType::TimeBasedScheduledSummaryReport);

	// todo (#228): append sub-schedule and group ID if they are defined
	report.appendUint16(static_cast<uint16_t>(listOfActivities.size()));
	for (const auto& match: listOfActivities) {
		// todo (#229): append sub-schedule and group ID if they are defined
		report.appendDefaultCUCTimeStamp(match.requestReleaseTime);
		report.append<ApplicationProcessUserId>(match.requestID.sourceID);
		report.append<ApplicationProcessId>(match.requestID.applicationID);
		report.append<SequenceCount>(match.requestID.sequenceCount);
	}
	handleMessage(report);
}

void TimeBasedSchedulingService::execute(Message& message) {
	switch (message.messageType) {
		case EnableTimeBasedScheduleExecutionFunction:
			enableScheduleExecution(message);
			break;
		case DisableTimeBasedScheduleExecutionFunction:
			disableScheduleExecution(message);
			break;
		case ResetTimeBasedSchedule:
			resetSchedule(message);
			break;
		case InsertActivities:
			insertActivities(message);
			break;
		case DeleteActivitiesById:
			deleteActivitiesByID(message);
			break;
		case TimeShiftActivitiesById:
			timeShiftActivitiesByID(message);
			break;
		case DetailReportActivitiesById:
			detailReportActivitiesByID(message);
			break;
		case ActivitiesSummaryReportById:
			summaryReportActivitiesByID(message);
			break;
		case TimeShiftALlScheduledActivities:
			timeShiftAllActivities(message);
			break;
		case DetailReportAllScheduledActivities:
			detailReportAllActivities(message);
			break;
		default:
			ErrorHandler::reportInternalError(ErrorHandler::OtherMessageType);
	}
}

#endif
