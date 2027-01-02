#include <limits>
#include "Helpers/AppProcessConfiguration.hpp"
#include "Helpers/AllReportTypes.hpp"
#include "Message.hpp"
#include "etl/algorithm.h"

void ApplicationProcessConfiguration::addReportTypes(Message& request,
    const etl::span<const ApplicationProcessId>& controlledApplications) {
	const uint8_t NumOfApplications = request.readUint8();
	for (uint8_t app = 0; app < NumOfApplications; app++) {
		const ApplicationProcessId ApplicationID = request.read<ApplicationProcessId>();
		const uint8_t NumOfServices = request.readUint8();
		if (not checkApplicationOfAppProcessConfigValid(request, ApplicationID, NumOfServices,
		                                                controlledApplications)) {
			continue;
		}
		if (NumOfServices == 0) {
			addAllReportsOfApplication(ApplicationID);
			continue;
		}

		for (uint8_t service = 0; service < NumOfServices; service++) {
			const ServiceTypeNum ServiceType = request.read<ServiceTypeNum>();
			const uint8_t NumOfMessages = request.readUint8();
			if (not checkServiceCanBeAdded(request, NumOfMessages, ServiceType)) {
				continue;
			}
			if (NumOfMessages == 0) {
				addAllReportsOfService(ApplicationID, ServiceType);
				continue;
			}

			for (uint8_t message = 0; message < NumOfMessages; message++) {
				checkAndAddReport(request, ApplicationID, ServiceType, request.read<MessageTypeNum>());
			}
		}
	}
}

void ApplicationProcessConfiguration::deleteReportTypes(Message& request) {
	const uint8_t NumOfApplications = request.readUint8();
	if (NumOfApplications == 0) {
		definitions.clear();
		return;
	}

	for (uint8_t app = 0; app < NumOfApplications; app++) {
		const ApplicationProcessId ApplicationID = request.read<ApplicationProcessId>();
		const uint8_t NumOfServices = request.readUint8();
		if (NumOfServices == 0) {
			deleteApplicationProcess(request, ApplicationID);
			continue;
		}
		if (not checkApplicationInConfiguration(request, ApplicationID, NumOfServices)) {
			continue;
		}

		for (uint8_t service = 0; service < NumOfServices; service++) {
			const ServiceTypeNum ServiceType = request.read<ServiceTypeNum>();
			const uint8_t NumOfMessages = request.readUint8();
			if (NumOfMessages == 0) {
				deleteServiceType(request, ApplicationID, ServiceType);
				continue;
			}
			if (not checkServiceTypeInConfiguration(request, ApplicationID, ServiceType, NumOfMessages)) {
				continue;
			}

			for (uint8_t message = 0; message < NumOfMessages; message++) {
				deleteReportType(request, ApplicationID, ServiceType, request.read<MessageTypeNum>());
			}
		}
	}
}

void ApplicationProcessConfiguration::addAllReportsOfApplication(ApplicationProcessId applicationID) {
	for (const auto& [serviceType, reportTypes]: AllReportTypes::MessagesOfService) {
		addAllReportsOfService(applicationID, serviceType);
	}
}

void ApplicationProcessConfiguration::addAllReportsOfService(ApplicationProcessId applicationID, ServiceTypeNum serviceType) {
	const auto KnownReportTypes = AllReportTypes::findReportTypes(serviceType);
	if (KnownReportTypes.empty()) {
		ErrorHandler::reportInternalError(ErrorHandler::InternalErrorType::ElementNotInArray);
		return;
	}
	const auto Definition = findOrAddDefinition(applicationID, serviceType);
	if (Definition) {
		Definition->get().assign(KnownReportTypes.begin(), KnownReportTypes.end());
	}
}

void ApplicationProcessConfiguration::checkAndAddReport(const Message& request, ApplicationProcessId applicationID,
    ServiceTypeNum serviceType, MessageTypeNum messageType) {
	const auto KnownReportTypes = AllReportTypes::findReportTypes(serviceType);
	if (KnownReportTypes.empty()) {
		ErrorHandler::reportInternalError(ErrorHandler::InternalErrorType::ElementNotInArray);
		return;
	}
	const auto Definition = findOrAddDefinition(applicationID, serviceType);
	if (not Definition) {
		return;
	}
	auto& reportTypes = Definition->get();
	if (reportTypes.size() >= KnownReportTypes.size()) {
		ErrorHandler::reportError(request, ErrorHandler::ExecutionStartErrorType::MaxReportTypesReached);
		return;
	}
	if (etl::find(reportTypes.begin(), reportTypes.end(), messageType) == reportTypes.end()) {
		reportTypes.push_back(messageType);
	}
}

etl::optional<etl::reference_wrapper<ApplicationProcessConfiguration::ReportTypeDefinitions>>
ApplicationProcessConfiguration::findOrAddDefinition(ApplicationProcessId applicationID, ServiceTypeNum serviceType) {
	const AppServiceKey Key{applicationID, serviceType};
	const auto Definition = definitions.find(Key);
	if (Definition != definitions.end()) {
		return etl::ref(Definition->second);
	}
	if (not ASSERT_INTERNAL(not definitions.full(), ErrorHandler::InternalErrorType::MapFull)) {
		return {};
	}
	return etl::ref(definitions.emplace(Key).first->second);
}

uint8_t ApplicationProcessConfiguration::countServicesOfApplication(ApplicationProcessId applicationID) const {
	return etl::count_if(definitions.begin(), definitions.end(), [applicationID](const auto& definition) {
		return applicationID == definition.first.first;
	});
}

uint8_t ApplicationProcessConfiguration::countReportsOfService(ApplicationProcessId applicationID, ServiceTypeNum serviceType) const {
	const auto Definition = definitions.find(AppServiceKey{applicationID, serviceType});
	if (Definition == definitions.end()) {
		return 0;
	}
	return Definition->second.size();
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

bool ApplicationProcessConfiguration::checkServiceCanBeAdded(Message& request, uint8_t numOfMessages,
    ServiceTypeNum serviceType) const {
	if (AllReportTypes::findReportTypes(serviceType).empty()) {
		rejectReportTypes(request, numOfMessages, ErrorHandler::ExecutionStartErrorType::NonExistentServiceTypeDefinition);
		return false;
	}

	return true;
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
	const auto FirstDefinition = definitions.lower_bound(AppServiceKey{applicationID, std::numeric_limits<ServiceTypeNum>::min()});
	const auto AfterLastDefinition = definitions.upper_bound(AppServiceKey{applicationID, std::numeric_limits<ServiceTypeNum>::max()});
	if (FirstDefinition == AfterLastDefinition) {
		ErrorHandler::reportError(request, ErrorHandler::ExecutionStartErrorType::NonExistentApplicationProcess);
		return;
	}
	definitions.erase(FirstDefinition, AfterLastDefinition);
}

void ApplicationProcessConfiguration::deleteServiceType(const Message& request, ApplicationProcessId applicationID,
    ServiceTypeNum serviceType) {
	if (definitions.erase(AppServiceKey{applicationID, serviceType}) == 0U) {
		ErrorHandler::reportError(request, ErrorHandler::ExecutionStartErrorType::NonExistentServiceTypeDefinition);
	}
}

void ApplicationProcessConfiguration::deleteReportType(const Message& request, ApplicationProcessId applicationID,
    ServiceTypeNum serviceType, MessageTypeNum messageType) {
	const auto Definition = definitions.find(AppServiceKey{applicationID, serviceType});
	if (Definition == definitions.end()) {
		ErrorHandler::reportError(request, ErrorHandler::ExecutionStartErrorType::NonExistentReportTypeDefinition);
		return;
	}
	auto& reportTypes = Definition->second;
	if (etl::erase(reportTypes, messageType) == 0) {
		ErrorHandler::reportError(request, ErrorHandler::ExecutionStartErrorType::NonExistentReportTypeDefinition);
		return;
	}
	if (reportTypes.empty()) {
		definitions.erase(Definition);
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
	const auto Definition = definitions.find(AppServiceKey{applicationID, serviceType});
	if (Definition == definitions.end()) {
		return false;
	}
	return etl::find(Definition->second.begin(), Definition->second.end(), messageType) != Definition->second.end();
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
		const ApplicationProcessId CurrentAppID = appServiceKey.first;
		if (CurrentAppID != previousAppID) {
			previousAppID = CurrentAppID;
			report.append<ApplicationProcessId>(CurrentAppID);
			report.appendUint8(countServicesOfApplication(CurrentAppID));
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
	const uint8_t NumOfInstructions = etl::max<uint8_t>(numOfMessages, 1);
	for (uint8_t currentInstructionNumber = 0; currentInstructionNumber < NumOfInstructions; currentInstructionNumber++) {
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
		const uint8_t NumOfMessages = request.readUint8();
		rejectReportTypes(request, NumOfMessages, errorType);
	}
}
