#include <limits>
#include "Helpers/AppProcessConfiguration.hpp"
#include "Helpers/AllReportTypes.hpp"
#include "Message.hpp"
#include "etl/algorithm.h"

void ApplicationProcessConfiguration::addAllReportsOfApplication(ApplicationProcessId applicationID) {
	for (const auto& [serviceType, reportTypes]: AllReportTypes::MessagesOfService) {
		addAllReportsOfService(applicationID, serviceType);
	}
}

void ApplicationProcessConfiguration::addAllReportsOfService(ApplicationProcessId applicationID, ServiceTypeNum serviceType) {
	const auto reportTypes = AllReportTypes::findReportTypes(serviceType);
	if (reportTypes.empty()) {
		ErrorHandler::reportInternalError(ErrorHandler::InternalErrorType::ElementNotInArray);
		return;
	}
	definitions[AppServiceKey{applicationID, serviceType}].assign(reportTypes.begin(), reportTypes.end());
}

void ApplicationProcessConfiguration::checkAndAddReport(const Message& request, ApplicationProcessId applicationID,
    ServiceTypeNum serviceType, MessageTypeNum messageType) {
	if (not checkMaxReportTypesReached(request, applicationID, serviceType)) {
		addReport(applicationID, serviceType, messageType);
	}
}

void ApplicationProcessConfiguration::addReport(ApplicationProcessId applicationID, ServiceTypeNum serviceType,
    MessageTypeNum messageType) {
	if (not isReportTypeAdded(applicationID, serviceType, messageType)) {
		definitions[AppServiceKey{applicationID, serviceType}].push_back(messageType);
	}
}

uint8_t ApplicationProcessConfiguration::countServicesOfApplication(ApplicationProcessId applicationID) const {
	return etl::count_if(definitions.begin(), definitions.end(), [applicationID](const auto& definition) {
		return applicationID == definition.first.first;
	});
}

uint8_t ApplicationProcessConfiguration::countReportsOfService(ApplicationProcessId applicationID, ServiceTypeNum serviceType) const {
	const auto definition = definitions.find(AppServiceKey{applicationID, serviceType});
	if (definition == definitions.end()) {
		return 0;
	}
	return definition->second.size();
}

bool ApplicationProcessConfiguration::checkApplicationOfAppProcessConfigValid(Message& request, ApplicationProcessId applicationID,
    uint8_t numOfServices, const etl::span<const ApplicationProcessId>& controlledApplications) {
	if (etl::find(controlledApplications.begin(), controlledApplications.end(), applicationID) ==
	    controlledApplications.end()) {
		rejectServiceBlocks(request, numOfServices, ErrorHandler::ExecutionStartErrorType::NotControlledApplication);
		return false;
	}
	return true;
}

bool ApplicationProcessConfiguration::checkServiceCanBeAdded(Message& request, ApplicationProcessId applicationID,
    uint8_t numOfMessages, ServiceTypeNum serviceType) const {
	if (AllReportTypes::findReportTypes(serviceType).empty()) {
		rejectReportTypes(request, numOfMessages, ErrorHandler::ExecutionStartErrorType::NonExistentServiceTypeDefinition);
		return false;
	}
	if ((not isServiceAdded(applicationID, serviceType)) and
	    (countServicesOfApplication(applicationID) >= ECSSMaxServiceTypeDefinitions)) {
		rejectReportTypes(request, numOfMessages, ErrorHandler::ExecutionStartErrorType::MaxServiceTypesReached);
		return false;
	}

	return true;
}

bool ApplicationProcessConfiguration::checkMaxReportTypesReached(const Message& request, ApplicationProcessId applicationID,
    ServiceTypeNum serviceType) const {
	const auto reportTypes = AllReportTypes::findReportTypes(serviceType);
	if (reportTypes.empty()) {
		ErrorHandler::reportInternalError(ErrorHandler::InternalErrorType::ElementNotInArray);
		return true;
	}
	if (countReportsOfService(applicationID, serviceType) >= reportTypes.size()) {
		ErrorHandler::reportError(request, ErrorHandler::ExecutionStartErrorType::MaxReportTypesReached);
		return true;
	}
	return false;
}

bool ApplicationProcessConfiguration::checkApplicationInConfiguration(Message& request, ApplicationProcessId applicationID,
    uint8_t numOfServices) const {
	if (not isApplicationEnabled(applicationID)) {
		rejectServiceBlocks(request, numOfServices, ErrorHandler::ExecutionStartErrorType::NonExistentApplicationProcess);
		return false;
	}
	return true;
}

bool ApplicationProcessConfiguration::checkServiceTypeInConfiguration(Message& request, ApplicationProcessId applicationID,
    ServiceTypeNum serviceType, uint8_t numOfMessages) const {
	if (not isServiceAdded(applicationID, serviceType)) {
		rejectReportTypes(request, numOfMessages, ErrorHandler::ExecutionStartErrorType::NonExistentServiceTypeDefinition);
		return false;
	}
	return true;
}

void ApplicationProcessConfiguration::deleteApplicationProcess(const Message& request, ApplicationProcessId applicationID) {
	const auto firstDefinition = definitions.lower_bound(AppServiceKey{applicationID, std::numeric_limits<ServiceTypeNum>::min()});
	const auto afterLastDefinition = definitions.upper_bound(AppServiceKey{applicationID, std::numeric_limits<ServiceTypeNum>::max()});
	if (firstDefinition == afterLastDefinition) {
		ErrorHandler::reportError(request, ErrorHandler::ExecutionStartErrorType::NonExistentApplicationProcess);
		return;
	}
	definitions.erase(firstDefinition, afterLastDefinition);
}

void ApplicationProcessConfiguration::deleteServiceType(const Message& request, ApplicationProcessId applicationID,
    ServiceTypeNum serviceType) {
	if (definitions.erase(AppServiceKey{applicationID, serviceType}) == 0U) {
		ErrorHandler::reportError(request, ErrorHandler::ExecutionStartErrorType::NonExistentServiceTypeDefinition);
	}
}

void ApplicationProcessConfiguration::deleteReportType(const Message& request, ApplicationProcessId applicationID,
    ServiceTypeNum serviceType, MessageTypeNum messageType) {
	const auto definition = definitions.find(AppServiceKey{applicationID, serviceType});
	if (definition == definitions.end()) {
		ErrorHandler::reportError(request, ErrorHandler::ExecutionStartErrorType::NonExistentReportTypeDefinition);
		return;
	}
	auto& reportTypes = definition->second;
	if (etl::erase(reportTypes, messageType) == 0) {
		ErrorHandler::reportError(request, ErrorHandler::ExecutionStartErrorType::NonExistentReportTypeDefinition);
		return;
	}
	if (reportTypes.empty()) {
		definitions.erase(definition);
	}
}

bool ApplicationProcessConfiguration::isApplicationEnabled(ApplicationProcessId targetAppID) const {
	return etl::any_of(definitions.begin(), definitions.end(), [targetAppID](const auto& definition) {
		return targetAppID == definition.first.first;
	});
}

bool ApplicationProcessConfiguration::isServiceAdded(ApplicationProcessId applicationID, ServiceTypeNum serviceType) const {
	return definitions.contains(AppServiceKey{applicationID, serviceType});
}

bool ApplicationProcessConfiguration::isReportTypeAdded(ApplicationProcessId applicationID, ServiceTypeNum serviceType,
    MessageTypeNum messageType) const {
	const auto definition = definitions.find(AppServiceKey{applicationID, serviceType});
	if (definition == definitions.end()) {
		return false;
	}
	return etl::find(definition->second.begin(), definition->second.end(), messageType) != definition->second.end();
}

void ApplicationProcessConfiguration::appendContentToReport(Message& report) const {
	uint8_t numberOfApplications = 0;
	ApplicationProcessId previousAppID = std::numeric_limits<ApplicationProcessId>::max();
	for (const auto& [appServiceKey, reportTypes]: definitions) {
		if (appServiceKey.first != previousAppID) {
			previousAppID = appServiceKey.first;
			numberOfApplications++;
		}
	}
	report.appendUint8(numberOfApplications);

	previousAppID = std::numeric_limits<ApplicationProcessId>::max();
	for (const auto& [appServiceKey, reportTypes]: definitions) {
		const ApplicationProcessId applicationID = appServiceKey.first;
		if (applicationID != previousAppID) {
			previousAppID = applicationID;
			report.append<ApplicationProcessId>(applicationID);
			report.appendUint8(countServicesOfApplication(applicationID));
		}

		report.append<ServiceTypeNum>(appServiceKey.second);
		report.appendUint8(reportTypes.size());
		for (const auto& messageType: reportTypes) {
			report.append<MessageTypeNum>(messageType);
		}
	}
}

void ApplicationProcessConfiguration::rejectReportTypes(Message& request, uint8_t numOfMessages,
    ErrorHandler::ExecutionStartErrorType errorType) {
	request.skipBytes(numOfMessages * sizeof(MessageTypeNum));
	const uint8_t numOfInstructions = etl::max<uint8_t>(numOfMessages, 1);
	for (uint8_t currentInstructionNumber = 0; currentInstructionNumber < numOfInstructions; currentInstructionNumber++) {
		ErrorHandler::reportError(request, errorType);
	}
}

void ApplicationProcessConfiguration::rejectServiceBlocks(Message& request, uint8_t numOfServices,
    ErrorHandler::ExecutionStartErrorType errorType) {
	if (numOfServices == 0) {
		ErrorHandler::reportError(request, errorType);
		return;
	}
	for (uint8_t currentServiceNumber = 0; currentServiceNumber < numOfServices; currentServiceNumber++) {
		request.skipBytes(sizeof(ServiceTypeNum));
		const uint8_t numOfMessages = request.readUint8();
		rejectReportTypes(request, numOfMessages, errorType);
	}
}
