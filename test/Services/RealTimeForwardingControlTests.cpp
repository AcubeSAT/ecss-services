#include <iostream>
#include <iterator>
#include <limits>
#include "ECSS_Definitions.hpp"
#include "ForwardingAndPacketHelper.hpp"
#include "Message.hpp"
#include "ServiceTests.hpp"
#include "Services/RealTimeForwardingControlService.hpp"
#include "Services/TestService.hpp"
#include "catch2/catch_all.hpp"

static RealTimeForwardingControlService& realTimeForwarding = Services.realTimeForwarding;

TEST_CASE("Add report types to the Application Process Configuration") {
	realTimeForwarding.applicationProcessConfiguration.definitions.clear();

	SECTION("Successful addition of report types to the Application Process Configuration") {
		Message request(RealTimeForwardingControlService::ServiceType,
		                RealTimeForwardingControlService::MessageType::AddReportTypesToAppProcessConfiguration,
		                Message::TC, ApplicationId);

		ForwardingAndPacketHelper::validReportTypes(request);

		MessageParser::execute(request);

		CHECK(ServiceTests::hasNoErrors());
		auto& applicationProcesses = realTimeForwarding.applicationProcessConfiguration.definitions;
		REQUIRE(applicationProcesses.size() == std::size(ForwardingAndPacketHelper::services));

		for (auto appID: ForwardingAndPacketHelper::applications) {
			for (uint8_t serviceIndex = 0; serviceIndex < std::size(ForwardingAndPacketHelper::services); serviceIndex++) {
				auto appServicePair = std::make_pair(appID, ForwardingAndPacketHelper::services[serviceIndex]);
				const auto Messages = ForwardingAndPacketHelper::messagesOfService(serviceIndex);
				const auto Definition = applicationProcesses.find(appServicePair);
				REQUIRE(Definition != applicationProcesses.end());
				const auto& reportTypes = Definition->second;
				REQUIRE(reportTypes.size() == Messages.size());

				for (auto messageType: Messages) {
					REQUIRE(std::find(reportTypes.begin(), reportTypes.end(), messageType) != reportTypes.end());
				}
			}
		}

		ServiceTests::reset();
	}

	SECTION("Requested Application Process is not controlled by the service") {
		Message request(RealTimeForwardingControlService::ServiceType,
		                RealTimeForwardingControlService::MessageType::AddReportTypesToAppProcessConfiguration,
		                Message::TC, ApplicationId);

		constexpr uint8_t NumOfApplications = 1;
		const ApplicationProcessId NotControlledApplicationID = ApplicationId + 1;
		request.appendUint8(NumOfApplications);
		request.append<ApplicationProcessId>(NotControlledApplicationID);
		request.appendUint8(ForwardingAndPacketHelper::AllServiceTypes);

		MessageParser::execute(request);

		constexpr uint8_t ExpectedErrors = 1;
		CHECK(ServiceTests::countErrors() == ExpectedErrors);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::ExecutionStartErrorType::NotControlledApplication) == ExpectedErrors);
		REQUIRE(realTimeForwarding.applicationProcessConfiguration.definitions.empty());

		ServiceTests::reset();
	}

	SECTION("The application process that hosts the service is controlled without being added") {
		Message request(RealTimeForwardingControlService::ServiceType,
		                RealTimeForwardingControlService::MessageType::AddReportTypesToAppProcessConfiguration,
		                Message::TC, ApplicationId);

		constexpr uint8_t NumOfApplications = 1;
		request.appendUint8(NumOfApplications);
		request.append<ApplicationProcessId>(ApplicationId);
		request.appendUint8(ForwardingAndPacketHelper::AllServiceTypes);

		auto& configuration = realTimeForwarding.applicationProcessConfiguration;
		REQUIRE(not configuration.isApplicationEnabled(ApplicationId));

		MessageParser::execute(request);

		CHECK(ServiceTests::hasNoErrors());
		REQUIRE(configuration.isApplicationEnabled(ApplicationId));

		ServiceTests::reset();
	}

	SECTION("Report types of existing service types, with the max service types reached") {
		Message request(RealTimeForwardingControlService::ServiceType,
		                RealTimeForwardingControlService::MessageType::AddReportTypesToAppProcessConfiguration,
		                Message::TC, ApplicationId);

		ForwardingAndPacketHelper::validReportTypes(request);

		auto& definitions = realTimeForwarding.applicationProcessConfiguration.definitions;
		for (auto serviceType: ForwardingAndPacketHelper::allServices) {
			definitions.insert({std::make_pair(ApplicationId, serviceType), {}});
		}
		CHECK(definitions.size() == ECSSMaxServiceTypeDefinitions);

		MessageParser::execute(request);

		CHECK(ServiceTests::hasNoErrors());
		REQUIRE(definitions.size() == ECSSMaxServiceTypeDefinitions);
		REQUIRE(definitions[std::make_pair(ApplicationId, ForwardingAndPacketHelper::services[0])].size() == std::size(ForwardingAndPacketHelper::messages1));
		REQUIRE(definitions[std::make_pair(ApplicationId, ForwardingAndPacketHelper::services[1])].size() == std::size(ForwardingAndPacketHelper::messages2));

		ServiceTests::reset();
	}

	SECTION("Max service types already reached") {
		Message request(RealTimeForwardingControlService::ServiceType,
		                RealTimeForwardingControlService::MessageType::AddReportTypesToAppProcessConfiguration,
		                Message::TC, ApplicationId);

		constexpr uint8_t FreeServiceTypeSlots = 1;
		ForwardingAndPacketHelper::validReportTypes(request);

		auto& configuration = realTimeForwarding.applicationProcessConfiguration;
		ForwardingAndPacketHelper::addUnusedServiceTypes(configuration, ApplicationId, ECSSMaxServiceTypeDefinitions - FreeServiceTypeSlots);
		CHECK(configuration.definitions.size() == ECSSMaxServiceTypeDefinitions - FreeServiceTypeSlots);

		MessageParser::execute(request);

		const auto ExpectedErrors = std::size(ForwardingAndPacketHelper::messages2);
		CHECK(ServiceTests::countErrors() == ExpectedErrors);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::ExecutionStartErrorType::MaxServiceTypesReached) == ExpectedErrors);
		REQUIRE(configuration.definitions.size() == ECSSMaxServiceTypeDefinitions);

		ServiceTests::reset();
	}

	SECTION("All report types already allowed") {
		Message request(RealTimeForwardingControlService::ServiceType,
		                RealTimeForwardingControlService::MessageType::AddReportTypesToAppProcessConfiguration,
		                Message::TC, ApplicationId);

		const ServiceTypeNum ServiceType = ForwardingAndPacketHelper::services[0];
		ForwardingAndPacketHelper::validReportTypes(request);

		auto& definitions = realTimeForwarding.applicationProcessConfiguration.definitions;
		for (auto& message: AllReportTypes::findReportTypes(ServiceType)) {
			definitions[std::make_pair(ApplicationId, ServiceType)].push_back(message);
		}

		MessageParser::execute(request);

		const auto ExpectedErrors = std::size(ForwardingAndPacketHelper::messages1);
		CHECK(ServiceTests::countErrors() == ExpectedErrors);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::ExecutionStartErrorType::MaxReportTypesReached) == ExpectedErrors);
		REQUIRE(definitions[std::make_pair(ApplicationId, ServiceType)].size() == AllReportTypes::findReportTypes(ServiceType).size());

		ServiceTests::reset();
	}

	SECTION("Max report types already reached") {
		Message request(RealTimeForwardingControlService::ServiceType,
		                RealTimeForwardingControlService::MessageType::AddReportTypesToAppProcessConfiguration,
		                Message::TC, ApplicationId);

		constexpr uint8_t FreeReportTypeSlots = 1;
		const ServiceTypeNum ServiceType1 = ForwardingAndPacketHelper::services[0];
		const ServiceTypeNum ServiceType2 = ForwardingAndPacketHelper::services[1];
		ForwardingAndPacketHelper::validReportTypes(request);

		auto& definitions = realTimeForwarding.applicationProcessConfiguration.definitions;

		auto appServicePair1 = std::make_pair(ApplicationId, ServiceType1);
		auto appServicePair2 = std::make_pair(ApplicationId, ServiceType2);
		REQUIRE(definitions[appServicePair1].empty());
		REQUIRE(definitions[appServicePair2].empty());

		const auto NumOfMessages1 = AllReportTypes::findReportTypes(ServiceType1).size();
		const auto NumOfMessages2 = AllReportTypes::findReportTypes(ServiceType2).size();

		ForwardingAndPacketHelper::addUnusedMessageTypes(definitions[appServicePair1], NumOfMessages1 - FreeReportTypeSlots);
		ForwardingAndPacketHelper::addUnusedMessageTypes(definitions[appServicePair2], NumOfMessages2 - FreeReportTypeSlots);
		REQUIRE(definitions[appServicePair1].size() == NumOfMessages1 - FreeReportTypeSlots);
		REQUIRE(definitions[appServicePair2].size() == NumOfMessages2 - FreeReportTypeSlots);

		MessageParser::execute(request);

		const auto ExpectedErrors = (std::size(ForwardingAndPacketHelper::messages1) - FreeReportTypeSlots) +
		                            (std::size(ForwardingAndPacketHelper::messages2) - FreeReportTypeSlots);
		CHECK(ServiceTests::countErrors() == ExpectedErrors);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::ExecutionStartErrorType::MaxReportTypesReached) == ExpectedErrors);
		REQUIRE(definitions.size() == std::size(ForwardingAndPacketHelper::services));
		REQUIRE(definitions[appServicePair1].size() == NumOfMessages1);
		REQUIRE(definitions[appServicePair2].size() == NumOfMessages2);

		ServiceTests::reset();
	}

	SECTION("Requested addition of duplicate report type definitions") {
		Message request(RealTimeForwardingControlService::ServiceType,
		                RealTimeForwardingControlService::MessageType::AddReportTypesToAppProcessConfiguration,
		                Message::TC, ApplicationId);

		ForwardingAndPacketHelper::duplicateReportTypes(request);

		MessageParser::execute(request);

		constexpr size_t ReportTypesPerService = 1;
		CHECK(ServiceTests::hasNoErrors());
		auto& applicationProcesses = realTimeForwarding.applicationProcessConfiguration.definitions;
		REQUIRE(applicationProcesses.size() == std::size(ForwardingAndPacketHelper::services));

		for (auto appID: ForwardingAndPacketHelper::applications) {
			for (auto& serviceType: ForwardingAndPacketHelper::services) {
				auto appServicePair = std::make_pair(appID, serviceType);
				const auto Definition = applicationProcesses.find(appServicePair);
				REQUIRE(Definition != applicationProcesses.end());
				const auto& reportTypes = Definition->second;
				REQUIRE(reportTypes.size() == ReportTypesPerService);
				REQUIRE(std::find(reportTypes.begin(), reportTypes.end(), ForwardingAndPacketHelper::messages1[0]) != reportTypes.end());
			}
		}

		ServiceTests::reset();
	}

	SECTION("Valid and invalid application-related requests combined") {
		Message request(RealTimeForwardingControlService::ServiceType,
		                RealTimeForwardingControlService::MessageType::AddReportTypesToAppProcessConfiguration,
		                Message::TC, ApplicationId);

		const ApplicationProcessId ApplicationID1 = ForwardingAndPacketHelper::validInvalidApplications[0];
		const ApplicationProcessId ApplicationID3 = ForwardingAndPacketHelper::validInvalidApplications[2];
		constexpr uint8_t FreeServiceTypeSlots = 1;
		constexpr uint8_t NotControlledApplications = 1;
		realTimeForwarding.controlledApplications.push_back(ApplicationID3);
		ForwardingAndPacketHelper::validInvalidReportTypes(request);

		auto& configuration = realTimeForwarding.applicationProcessConfiguration;
		ForwardingAndPacketHelper::addUnusedServiceTypes(configuration, ApplicationID3, ECSSMaxServiceTypeDefinitions - FreeServiceTypeSlots);
		CHECK(configuration.definitions.size() == ECSSMaxServiceTypeDefinitions - FreeServiceTypeSlots);

		MessageParser::execute(request);

		constexpr auto NotControlledReportTypes = ForwardingAndPacketHelper::ReportTypesOfServices;
		const auto ReportTypesWithoutServiceTypeSlot = std::size(ForwardingAndPacketHelper::messages2);
		const uint8_t ServicesWithOneReportType = ForwardingAndPacketHelper::countServicesWithOneReportType();
		CHECK(ServiceTests::countErrors() == NotControlledReportTypes + ReportTypesWithoutServiceTypeSlot + ServicesWithOneReportType);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::ExecutionStartErrorType::NotControlledApplication) == NotControlledReportTypes);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::ExecutionStartErrorType::MaxServiceTypesReached) == ReportTypesWithoutServiceTypeSlot);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::ExecutionStartErrorType::MaxReportTypesReached) == ServicesWithOneReportType);

		const auto ControlledApplications = std::size(ForwardingAndPacketHelper::validInvalidApplications) - NotControlledApplications;
		auto& definitions = configuration.definitions;
		REQUIRE(definitions.size() == ControlledApplications * ECSSMaxServiceTypeDefinitions);
		for (auto serviceType: ForwardingAndPacketHelper::allServices) {
			REQUIRE(definitions.find(std::make_pair(ApplicationID1, serviceType)) != definitions.end());
		}

		ServiceTests::reset();
	}

	SECTION("Valid addition of all report types of a specified service type") {
		Message request(RealTimeForwardingControlService::ServiceType,
		                RealTimeForwardingControlService::MessageType::AddReportTypesToAppProcessConfiguration,
		                Message::TC, ApplicationId);

		ForwardingAndPacketHelper::validAllReportsOfService(request);

		MessageParser::execute(request);

		CHECK(ServiceTests::hasNoErrors());
		auto& applicationProcesses = realTimeForwarding.applicationProcessConfiguration.definitions;
		for (auto serviceType: ForwardingAndPacketHelper::services) {
			REQUIRE(applicationProcesses[std::make_pair(ApplicationId, serviceType)].size() ==
			        AllReportTypes::findReportTypes(serviceType).size());
		}

		ServiceTests::reset();
	}

	SECTION("Addition of all report types of a service type, combined with invalid requests") {
		Message request(RealTimeForwardingControlService::ServiceType,
		                RealTimeForwardingControlService::MessageType::AddReportTypesToAppProcessConfiguration,
		                Message::TC, ApplicationId);

		const ApplicationProcessId ApplicationID1 = ForwardingAndPacketHelper::validInvalidApplications[0];
		const ApplicationProcessId ApplicationID2 = ForwardingAndPacketHelper::validInvalidApplications[1];
		realTimeForwarding.controlledApplications.push_back(ApplicationID2);
		ForwardingAndPacketHelper::validInvalidAllReportsOfService(request);

		MessageParser::execute(request);

		constexpr auto NotControlledReportTypes = ForwardingAndPacketHelper::ReportTypesOfServices;
		CHECK(ServiceTests::countErrors() == NotControlledReportTypes);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::ExecutionStartErrorType::NotControlledApplication) == NotControlledReportTypes);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::ExecutionStartErrorType::MaxServiceTypesReached) == 0);

		auto& definitions = realTimeForwarding.applicationProcessConfiguration.definitions;
		REQUIRE(definitions.size() == ECSSMaxServiceTypeDefinitions + std::size(ForwardingAndPacketHelper::services));

		REQUIRE(realTimeForwarding.applicationProcessConfiguration.countServicesOfApplication(ApplicationID1) == ECSSMaxServiceTypeDefinitions);
		REQUIRE(realTimeForwarding.applicationProcessConfiguration.countServicesOfApplication(ApplicationID2) == std::size(ForwardingAndPacketHelper::services));

		for (auto& serviceType: ForwardingAndPacketHelper::allServices) {
			REQUIRE(definitions[std::make_pair(ApplicationID1, serviceType)].size() ==
			        AllReportTypes::findReportTypes(serviceType).size());
		}
		for (auto& serviceType: ForwardingAndPacketHelper::services) {
			REQUIRE(definitions[std::make_pair(ApplicationID2, serviceType)].size() ==
			        AllReportTypes::findReportTypes(serviceType).size());
		}

		ServiceTests::reset();
	}

	SECTION("Valid addition of all report types of an application process") {
		Message request(RealTimeForwardingControlService::ServiceType,
		                RealTimeForwardingControlService::MessageType::AddReportTypesToAppProcessConfiguration,
		                Message::TC, ApplicationId);

		ForwardingAndPacketHelper::validAllReportsOfApp(request);

		MessageParser::execute(request);

		CHECK(ServiceTests::hasNoErrors());
		auto& definitions = realTimeForwarding.applicationProcessConfiguration.definitions;
		REQUIRE(definitions.size() == ECSSMaxServiceTypeDefinitions);

		for (auto serviceType: ForwardingAndPacketHelper::allServices) {
			REQUIRE(std::equal(definitions[std::make_pair(ApplicationId, serviceType)].begin(),
			                   definitions[std::make_pair(ApplicationId, serviceType)].end(),
			                   AllReportTypes::findReportTypes(serviceType).begin()));
		}

		ServiceTests::reset();
	}

	SECTION("Addition of all report types of an application process, combined with invalid request") {
		Message request(RealTimeForwardingControlService::ServiceType,
		                RealTimeForwardingControlService::MessageType::AddReportTypesToAppProcessConfiguration,
		                Message::TC, ApplicationId);

		const ApplicationProcessId ApplicationID2 = ForwardingAndPacketHelper::validInvalidApplications[1];
		realTimeForwarding.controlledApplications.push_back(ApplicationID2);
		ForwardingAndPacketHelper::validInvalidAllReportsOfApp(request);

		MessageParser::execute(request);

		constexpr uint8_t NotControlledApplications = 1;
		constexpr auto NotControlledReportTypes = ForwardingAndPacketHelper::ReportTypesOfServices;
		CHECK(ServiceTests::countErrors() == NotControlledReportTypes);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::ExecutionStartErrorType::NotControlledApplication) == NotControlledReportTypes);
		auto& definitions = realTimeForwarding.applicationProcessConfiguration.definitions;

		const auto ControlledApplications = std::size(ForwardingAndPacketHelper::validInvalidApplications) - NotControlledApplications;
		REQUIRE(definitions.size() == ControlledApplications * ECSSMaxServiceTypeDefinitions);

		ServiceTests::reset();
	}
}

ApplicationProcessId applicationsToFill[] = {1};
ServiceTypeNum servicesToFill[] = {3, 5};
ServiceTypeNum allServicesToFill[] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15};
ServiceTypeNum redundantServicesToFill[] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17};
uint8_t messagesToFill1[] = {HousekeepingService::MessageType::HousekeepingPeriodicPropertiesReport,
                        HousekeepingService::MessageType::HousekeepingParametersReport};

uint8_t messagesToFill2[] = {EventReportService::MessageType::InformativeEventReport,
                        EventReportService::MessageType::DisabledListEventReport};

/**
 * Returns true, if the defined application exists in the application process configuration map.
 */
bool isApplicationEnabled(ApplicationProcessId targetAppID) {
	auto& definitions = realTimeForwarding.applicationProcessConfiguration.definitions;
	return std::any_of(std::begin(definitions), std::end(definitions), [targetAppID](auto definition) { return targetAppID == definition.first.first; });
}

/**
 * Returns true, if the defined service type exists in the application process configuration map.
 */
bool isServiceTypeEnabled(ApplicationProcessId applicationID, ServiceTypeNum targetService) {
	auto& definitions = realTimeForwarding.applicationProcessConfiguration.definitions;
	return std::any_of(std::begin(definitions), std::end(definitions), [applicationID, targetService](auto definition) { return applicationID == definition.first.first and targetService == definition.first.second; });
}

/**
 * Check if configuration is initialized properly for testing
 */
void checkAppProcessConfig() {
	auto& applicationProcesses = realTimeForwarding.applicationProcessConfiguration.definitions;

	for (auto appID: applicationsToFill) {
		REQUIRE(isApplicationEnabled(appID));

		for (auto serviceType: ForwardingAndPacketHelper::services) {
			auto appServicePair = std::make_pair(appID, serviceType);
			REQUIRE(isServiceTypeEnabled(appID, serviceType));
			REQUIRE(applicationProcesses[appServicePair].size() == 2);

			for (auto messageType: messagesToFill1) {
				REQUIRE(std::find(applicationProcesses[appServicePair].begin(),
				                  applicationProcesses[appServicePair].end(),
				                  messageType) != applicationProcesses[appServicePair].end());
			}
		}
	}
}

/**
 * Initialize the configuration for testing
 */
void initializeAppProcessConfig() {
	for (auto appID: applicationsToFill) {
		for (auto serviceType: ForwardingAndPacketHelper::services) {
			auto appServicePair = std::make_pair(appID, serviceType);
			for (auto messageType: messagesToFill1) {
				realTimeForwarding.applicationProcessConfiguration.definitions[appServicePair].push_back(
				    messageType);
			}
		}
	}
	checkAppProcessConfig();
}

/**
 * Lets ST[14] release TM[14,4] of the application process that hosts it, so that the tests can read the report
 */
void forwardConfigurationContentReport() {
	realTimeForwarding.applicationProcessConfiguration.definitions[std::make_pair(ApplicationId, RealTimeForwardingControlService::ServiceType)].push_back(
	    RealTimeForwardingControlService::MessageType::AppProcessConfigurationContentReport);
}

/**
 * Reads the service type definition that forwardConfigurationContentReport() adds
 */
void checkForwardedConfigurationContentReport(Message& report) {
	constexpr uint8_t forwardedReportTypes = 1;
	REQUIRE(report.readUint8() == RealTimeForwardingControlService::ServiceType);
	REQUIRE(report.readUint8() == forwardedReportTypes);
	REQUIRE(report.readUint8() == RealTimeForwardingControlService::MessageType::AppProcessConfigurationContentReport);
}

void initializeAppProcessForwardControlConfiguration() {
	uint8_t applications2[] = {1, 2, 3};
	for (auto appID: applications2) {
		for (auto serviceType: ForwardingAndPacketHelper::services) {
			auto appServicePair = std::make_pair(appID, serviceType);
			for (auto messageType: ForwardingAndPacketHelper::messages1) {
				realTimeForwarding.applicationProcessConfiguration.definitions[appServicePair].push_back(
				    messageType);
			}
		}
	}
	checkAppProcessConfig();
}

/**
 * Check if configuration is initialized properly for testing with a 2nd sequence of data
 */
void checkAppProcessConfig2() {
	auto& applicationProcesses = realTimeForwarding.applicationProcessConfiguration.definitions;
	ApplicationProcessId applications2[] = {1, 2, 3};

	uint8_t numOfApplications = 3;
	uint8_t numOfMessagesPerService = 2;

	for (uint8_t i = 0; i < numOfApplications; i++) {
		ApplicationProcessId appID = applications2[i];
		REQUIRE(isApplicationEnabled(appID));

		uint8_t numOfServices = (i == 2) ? 15 : 2;
		ServiceTypeNum* serviceTypes = (i == 2) ? allServicesToFill : servicesToFill;

		for (uint8_t j = 0; j < numOfServices; j++) {
			ServiceTypeNum serviceType = serviceTypes[j];
			uint8_t* messages = (i == 2) ? messagesToFill2 : messagesToFill1;

			REQUIRE(isServiceTypeEnabled(appID, serviceType));
			auto appServicePair = std::make_pair(appID, serviceType);
			REQUIRE(applicationProcesses[appServicePair].size() == 2);

			for (uint8_t k = 0; k < numOfMessagesPerService; k++) {
				MessageTypeNum messageType = messages[k];
				REQUIRE(std::find(applicationProcesses[appServicePair].begin(),
				                  applicationProcesses[appServicePair].end(),
				                  messageType) != applicationProcesses[appServicePair].end());
			}
		}
	}
}

/**
 * Initialize the configuration for testing with a 2nd sequence of data
 */
void initializeAppProcessConfig2() {
	uint8_t numOfApplications = 3;
	uint8_t numOfMessagesPerService = 2;

	ApplicationProcessId applications2[] = {1, 2, 3};

	for (uint8_t i = 0; i < numOfApplications; i++) {
		ApplicationProcessId appID = applications2[i];
		uint8_t numOfServices = (i == 2) ? 15 : 2;
		ServiceTypeNum* serviceTypes = (i == 2) ? allServicesToFill : servicesToFill;

		for (uint8_t j = 0; j < numOfServices; j++) {
			ServiceTypeNum serviceType = serviceTypes[j];
			uint8_t* messages = (i == 2) ? messagesToFill2 : messagesToFill1;

			for (uint8_t k = 0; k < numOfMessagesPerService; k++) {
				MessageTypeNum messageType = messages[k];
				realTimeForwarding.applicationProcessConfiguration.definitions[std::make_pair(appID, serviceType)].push_back(
				    messageType);
			}
		}
	}
	checkAppProcessConfig2();
}

/**
 * Fill the input message with a predefined sequence of report definitions where the
 * requested service type is not present in the application process configuration
 * @param request
 */
void serviceNotInApplication(Message& request) {
	uint8_t numOfApplications = 1;
	uint8_t numOfServicesPerApp = 2;
	uint8_t numOfMessagesPerService = 2;

	request.appendUint8(numOfApplications);

	for (auto appID: applicationsToFill) {
		request.append<ApplicationProcessId>(appID);
		request.appendUint8(numOfServicesPerApp);

		for (uint8_t j = 0; j < numOfServicesPerApp; j++) {
			ServiceTypeNum nonExistingService = 13; // add arbitrary, non-existing service type
			request.appendUint8(nonExistingService);
			request.appendUint8(numOfMessagesPerService);
			uint8_t* messages = (j == 0) ? messagesToFill1 : messagesToFill2;

			for (uint8_t k = 0; k < numOfMessagesPerService; k++) {
				request.append<MessageTypeNum>(messages[k]);
			}
		}
	}
}

/**
 * Fill the input message with a predefined sequence of report definitions where the
 * requested message type is not present in the application process configuration
 * @param request
 */
void messageNotInApplication(Message& request) {
	uint8_t numOfApplications = 1;
	uint8_t numOfServicesPerApp = 2;
	uint8_t numOfMessagesPerService = 2;

	request.appendUint8(numOfApplications);

	for (auto appID: applicationsToFill) {
		request.append<ApplicationProcessId>(appID);
		request.appendUint8(numOfServicesPerApp);

		for (uint8_t j = 0; j < numOfServicesPerApp; j++) {
			ServiceTypeNum serviceType = ForwardingAndPacketHelper::services[j];
			request.append<ServiceTypeNum>(serviceType);
			request.appendUint8(numOfMessagesPerService);

			for (uint8_t k = 0; k < numOfMessagesPerService; k++) {
				uint8_t nonExistingMessage =
				    RealTimeForwardingControlService::MessageType::EventReportConfigurationContentReport;
				request.appendUint8(nonExistingMessage);
			}
		}
	}
}

/**
 * Fill the input message with a predefined sequence of valid report definitions that
 * need to be deleted.
 * @param request
 */
void deleteValidReportTypes(Message& request) {
	uint8_t numOfApplications = 1;
	uint8_t numOfServicesPerApp = 2;
	uint8_t numOfMessagesPerService = 1;

	request.appendUint8(numOfApplications);

	for (auto appID: applicationsToFill) {
		request.append<ApplicationProcessId>(appID);
		request.appendUint8(numOfServicesPerApp);

		for (uint8_t j = 0; j < numOfServicesPerApp; j++) {
			ServiceTypeNum serviceType = ForwardingAndPacketHelper::services[j];
			request.append<ServiceTypeNum>(serviceType);
			request.appendUint8(numOfMessagesPerService);

			for (uint8_t k = 0; k < numOfMessagesPerService; k++) {
				request.append<MessageTypeNum>(messagesToFill1[k]);
			}
		}
	}
}

/**
 * Fill the input message with a predefined sequence of report definitions that
 * once deleted result in an empty service report definition.
 * @param request
 */
void deleteReportEmptyService(Message& request) {
	uint8_t numOfApplications = 1;
	uint8_t numOfServicesPerApp = 1;
	uint8_t numOfMessagesPerService = 2;

	request.appendUint8(numOfApplications);

	for (auto appID: applicationsToFill) {
		request.append<ApplicationProcessId>(appID);
		request.appendUint8(numOfServicesPerApp);

		for (uint8_t j = 0; j < numOfServicesPerApp; j++) {
			ServiceTypeNum serviceType = ForwardingAndPacketHelper::services[j];
			request.append<ServiceTypeNum>(serviceType);
			request.appendUint8(numOfMessagesPerService);

			for (uint8_t k = 0; k < numOfMessagesPerService; k++) {
				request.append<MessageTypeNum>(messagesToFill1[k]);
			}
		}
	}
}

/**
 * Fill the input message with a predefined sequence of message report definitions that
 * once deleted result in an empty application process report definition.
 * @param request
 */
void deleteReportEmptyApplication(Message& request) {
	uint8_t numOfApplications = 1;
	uint8_t numOfServicesPerApp = 2;
	uint8_t numOfMessagesPerService = 2;

	request.appendUint8(numOfApplications);

	for (auto appID: applicationsToFill) {
		request.append<ApplicationProcessId>(appID);
		request.appendUint8(numOfServicesPerApp);

		for (uint8_t j = 0; j < numOfServicesPerApp; j++) {
			ServiceTypeNum serviceType = servicesToFill[j];
			request.append<ServiceTypeNum>(serviceType);
			request.appendUint8(numOfMessagesPerService);

			for (uint8_t k = 0; k < numOfMessagesPerService; k++) {
				request.append<MessageTypeNum>(messagesToFill1[k]);
			}
		}
	}
}

/**
 * Fill the input message with a predefined sequence of application process report definitions that
 * need to be deleted.
 * @param request
 */
void deleteApplicationProcess(Message& request) {
	uint8_t numOfApplications = 1;
	uint8_t numOfServicesPerApp = 0;

	request.appendUint8(numOfApplications);
	request.append<ApplicationProcessId >(applicationsToFill[0]);
	request.append(numOfServicesPerApp);
}

/**
 * Fill the input message with a predefined sequence of service report definitions that
 * need to be deleted.
 * @param request
 */
void deleteService(Message& request) {
	uint8_t numOfApplications = 1;
	uint8_t numOfServicesPerApp = 1;
	uint8_t numOfMessagesPerService = 0;

	request.appendUint8(numOfApplications);
	for (auto appID: applicationsToFill) {
		request.append<ApplicationProcessId>(appID);
		request.appendUint8(numOfServicesPerApp);

		for (uint8_t j = 0; j < numOfServicesPerApp; j++) {
			ServiceTypeNum serviceType = ForwardingAndPacketHelper::services[j];
			request.append<ServiceTypeNum>(serviceType);
			request.appendUint8(numOfMessagesPerService);
		}
	}
}

/**
 * Fill the input message with a predefined sequence of service report definitions that
 * once deleted result in an empty application process report definition.
 * @param request
 */
void deleteServiceEmptyApplication(Message& request) {
	uint8_t numOfApplications = 1;
	uint8_t numOfServicesPerApp = 2;
	uint8_t numOfMessagesPerService = 0;

	request.appendUint8(numOfApplications);
	for (auto appID: applicationsToFill) {
		request.append<ApplicationProcessId>(appID);
		request.appendUint8(numOfServicesPerApp);

		for (uint8_t j = 0; j < numOfServicesPerApp; j++) {
			ServiceTypeNum serviceType = ForwardingAndPacketHelper::services[j];
			request.append<ServiceTypeNum>(serviceType);
			request.appendUint8(numOfMessagesPerService);
		}
	}
}

/**
 * Fill the input message with a predefined sequence of both valid and invalid report definitions
 * that need to be deleted.
 * @param request
 */
void deleteValidInvalidReportTypes(Message& request) {
	uint8_t numOfApplications = 4;
	uint8_t numOfServices = 2;
	uint8_t numOfMessages = 2;
	ApplicationProcessId validInvalidApplications[] = {1, 99, 3, 2}; // one invalid and three valid
	ServiceTypeNum validInvalidServices[][2] = {{3, 9}, {3, 5}, {1, 8}, {3, 5}};
	uint8_t validInvalidMessages[] = {EventReportService::MessageType::DisabledListEventReport,
	                                  HousekeepingService::MessageType::HousekeepingParametersReport};

	request.appendUint8(numOfApplications);
	for (uint8_t i = 0; i < numOfApplications; i++) {
		ApplicationProcessId appID = validInvalidApplications[i];

		request.append<ApplicationProcessId>(appID);
		request.appendUint8(numOfServices);

		for (uint8_t j = 0; j < numOfServices; j++) {
			ServiceTypeNum serviceType = validInvalidServices[i][j];
			uint8_t* messages = (i == 2) ? validInvalidMessages : messagesToFill1;

			request.append<ServiceTypeNum>(serviceType);
			request.appendUint8(numOfMessages);

			for (uint8_t k = 0; k < numOfMessages; k++) {
				MessageTypeNum messageType = messages[k];
				request.append<MessageTypeNum>(messageType);
			}
		}
	}
}

TEST_CASE("Delete report types from the Application Process Configuration") {
	realTimeForwarding.applicationProcessConfiguration.definitions.clear();

	SECTION("Empty the application process configuration") {
		Message request(RealTimeForwardingControlService::ServiceType,
		                RealTimeForwardingControlService::MessageType::DeleteReportTypesFromAppProcessConfiguration,
		                Message::TC, ApplicationId);
		uint8_t numOfApplications = 0;
		request.appendUint8(numOfApplications);
		initializeAppProcessConfig();

		MessageParser::execute(request);

		CHECK(ServiceTests::hasNoErrors());
		REQUIRE(realTimeForwarding.applicationProcessConfiguration.definitions.empty());

		ServiceTests::reset();
	}

	SECTION("Requested application, is not present in the application process configuration") {
		Message request(RealTimeForwardingControlService::ServiceType,
		                RealTimeForwardingControlService::MessageType::DeleteReportTypesFromAppProcessConfiguration,
		                Message::TC, ApplicationId);
		uint8_t numOfApplications = 1;
		ApplicationProcessId applicationID = 2;
		request.appendUint8(numOfApplications);
		request.append<ApplicationProcessId>(applicationID);
		initializeAppProcessConfig();

		MessageParser::execute(request);

		CHECK(ServiceTests::countErrors() == 1);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::ExecutionStartErrorType::NonExistentApplicationProcess) == 1);
		checkAppProcessConfig();

		ServiceTests::reset();
	}

	SECTION("Requested service type, not present in the application process configuration") {
		Message request(RealTimeForwardingControlService::ServiceType,
		                RealTimeForwardingControlService::MessageType::DeleteReportTypesFromAppProcessConfiguration,
		                Message::TC, ApplicationId);
		serviceNotInApplication(request);
		initializeAppProcessConfig();

		MessageParser::execute(request);

		const auto ExpectedErrors = std::size(messagesToFill1) + std::size(messagesToFill2);
		CHECK(ServiceTests::countErrors() == ExpectedErrors);
		CHECK(ServiceTests::countThrownErrors(
		          ErrorHandler::ExecutionStartErrorType::NonExistentServiceTypeDefinition) == ExpectedErrors);
		checkAppProcessConfig();

		ServiceTests::reset();
	}

	SECTION("Requested report type, not present in the application process configuration") {
		Message request(RealTimeForwardingControlService::ServiceType,
		                RealTimeForwardingControlService::MessageType::DeleteReportTypesFromAppProcessConfiguration,
		                Message::TC, ApplicationId);
		messageNotInApplication(request);
		initializeAppProcessConfig();

		MessageParser::execute(request);

		CHECK(ServiceTests::countErrors() == 4);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::ExecutionStartErrorType::NonExistentReportTypeDefinition) ==
		      4);
		checkAppProcessConfig();

		ServiceTests::reset();
	}

	SECTION("Valid deletion of report types from the application process configuration") {
		Message request(RealTimeForwardingControlService::ServiceType,
		                RealTimeForwardingControlService::MessageType::DeleteReportTypesFromAppProcessConfiguration,
		                Message::TC, ApplicationId);
		ApplicationProcessId applicationID = 1;
		deleteValidReportTypes(request);
		initializeAppProcessConfig();

		MessageParser::execute(request);

		CHECK(ServiceTests::hasNoErrors());
		auto& applicationProcesses = realTimeForwarding.applicationProcessConfiguration.definitions;

		REQUIRE(applicationProcesses.size() == 2);
		REQUIRE(applicationProcesses[std::make_pair(applicationID, ForwardingAndPacketHelper::services[0])].size() == 1);
		REQUIRE(applicationProcesses[std::make_pair(applicationID, ForwardingAndPacketHelper::services[1])].size() == 1);

		ServiceTests::reset();
	}

	SECTION("Report type deletion, results in empty service type") {
		Message request(RealTimeForwardingControlService::ServiceType,
		                RealTimeForwardingControlService::MessageType::DeleteReportTypesFromAppProcessConfiguration,
		                Message::TC, ApplicationId);
		ApplicationProcessId applicationID = 1;
		deleteReportEmptyService(request);
		initializeAppProcessConfig();

		auto& applicationProcesses = realTimeForwarding.applicationProcessConfiguration.definitions;
		REQUIRE(realTimeForwarding.applicationProcessConfiguration.definitions.size() == 2);

		MessageParser::execute(request);

		CHECK(ServiceTests::hasNoErrors());
		REQUIRE(applicationProcesses.size() == 1);
		REQUIRE(isServiceTypeEnabled(applicationID, ForwardingAndPacketHelper::services[1]));

		ServiceTests::reset();
	}

	SECTION("Report type deletion, results in empty application process definition") {
		Message request(RealTimeForwardingControlService::ServiceType,
		                RealTimeForwardingControlService::MessageType::DeleteReportTypesFromAppProcessConfiguration,
		                Message::TC, ApplicationId);
		deleteReportEmptyApplication(request);
		initializeAppProcessConfig();

		MessageParser::execute(request);

		CHECK(ServiceTests::hasNoErrors());
		auto& applicationProcesses = realTimeForwarding.applicationProcessConfiguration.definitions;

		REQUIRE(applicationProcesses.empty());

		ServiceTests::reset();
	}

	SECTION("Delete an application process, from the application process configuration") {
		Message request(RealTimeForwardingControlService::ServiceType,
		                RealTimeForwardingControlService::MessageType::DeleteReportTypesFromAppProcessConfiguration,
		                Message::TC, ApplicationId);
		deleteApplicationProcess(request);
		initializeAppProcessConfig();

		MessageParser::execute(request);

		CHECK(ServiceTests::hasNoErrors());
		auto& applicationProcesses = realTimeForwarding.applicationProcessConfiguration.definitions;

		REQUIRE(applicationProcesses.empty());

		ServiceTests::reset();
	}

	SECTION("Delete a service type, from the application process configuration") {
		Message request(RealTimeForwardingControlService::ServiceType,
		                RealTimeForwardingControlService::MessageType::DeleteReportTypesFromAppProcessConfiguration,
		                Message::TC, ApplicationId);
		ApplicationProcessId applicationID = 1;
		deleteService(request);
		initializeAppProcessConfig();

		MessageParser::execute(request);

		CHECK(ServiceTests::hasNoErrors());
		auto& applicationProcesses = realTimeForwarding.applicationProcessConfiguration.definitions;

		REQUIRE(applicationProcesses.size() == 1);
		REQUIRE(not isServiceTypeEnabled(applicationID, ForwardingAndPacketHelper::services[0]));

		ServiceTests::reset();
	}

	SECTION("Service type deletion, results in empty application process") {
		Message request(RealTimeForwardingControlService::ServiceType,
		                RealTimeForwardingControlService::MessageType::DeleteReportTypesFromAppProcessConfiguration,
		                Message::TC, ApplicationId);
		deleteServiceEmptyApplication(request);
		initializeAppProcessConfig();
		auto& applicationProcesses = realTimeForwarding.applicationProcessConfiguration.definitions;
		REQUIRE(not applicationProcesses.empty());

		MessageParser::execute(request);

		CHECK(ServiceTests::hasNoErrors());
		REQUIRE(applicationProcesses.empty());

		ServiceTests::reset();
	}

	SECTION("Valid and invalid requests to delete report types, combined") {
		Message request(RealTimeForwardingControlService::ServiceType,
		                RealTimeForwardingControlService::MessageType::DeleteReportTypesFromAppProcessConfiguration,
		                Message::TC, ApplicationId);
		ApplicationProcessId remainingApps[] = {1, 3};
		uint8_t remainingMessage[] = {EventReportService::MessageType::InformativeEventReport};

		deleteValidInvalidReportTypes(request);
		initializeAppProcessConfig2();

		MessageParser::execute(request);

		constexpr uint8_t ServicesPerApplication = 2;
		constexpr uint8_t ReportTypesPerService = 2;
		constexpr uint8_t NonExistentApplicationErrors = ServicesPerApplication * ReportTypesPerService;
		constexpr uint8_t NonExistentServiceTypeErrors = ReportTypesPerService;
		constexpr uint8_t NonExistentReportTypeErrors = ServicesPerApplication;
		CHECK(ServiceTests::countErrors() == NonExistentApplicationErrors + NonExistentServiceTypeErrors + NonExistentReportTypeErrors);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::ExecutionStartErrorType::NonExistentApplicationProcess) == NonExistentApplicationErrors);
		CHECK(ServiceTests::countThrownErrors(
		          ErrorHandler::ExecutionStartErrorType::NonExistentServiceTypeDefinition) == NonExistentServiceTypeErrors);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::ExecutionStartErrorType::NonExistentReportTypeDefinition) ==
		      NonExistentReportTypeErrors);

		auto& definitions = realTimeForwarding.applicationProcessConfiguration.definitions;

		REQUIRE(definitions.size() == 16);
		for (auto appID: remainingApps) {
			REQUIRE(isApplicationEnabled(appID));
		}
		REQUIRE(std::count_if(std::begin(definitions), std::end(definitions), [&remainingApps](auto& definition) { 
			return std::find(std::begin(remainingApps), std::end(remainingApps), definition.first.first) != 
			std::end(remainingApps); 
			}) == 16);

		// Check for appID = 1
		ApplicationProcessId appID1 = remainingApps[0];
		REQUIRE(std::count_if(std::begin(definitions), std::end(definitions), [appID1](auto& definition) { return appID1 == definition.first.first; }) == 1);
		REQUIRE(not isServiceTypeEnabled(appID1, ForwardingAndPacketHelper::services[0]));
		auto appServicePair = std::make_pair(appID1, ForwardingAndPacketHelper::services[1]);
		REQUIRE(definitions[appServicePair].size() == 2);

		for (auto& message: messagesToFill1) {
			REQUIRE(std::find(definitions[appServicePair].begin(),
			                  definitions[appServicePair].end(),
			                  message) != definitions[appServicePair].end());
		}

		// Check for appID = 2
		ApplicationProcessId appID2 = 2;
		REQUIRE(std::count_if(std::begin(definitions), std::end(definitions), [appID2](auto& definition) { return appID2 == definition.first.first; }) == 0);

		// Check for appID = 3
		ApplicationProcessId appID3 = remainingApps[1];
		REQUIRE(std::count_if(std::begin(definitions), std::end(definitions), [appID3](auto& definition) { return appID3 == definition.first.first; }) == 15);

		for (uint8_t i = 0; i < 15; i++) {
			uint8_t numOfMessages = (i == 0 or i == 7) ? 1 : 2; // we only deleted one report from services 1 and 8
			uint8_t* messages = (i == 0 or i == 7) ? remainingMessage : messagesToFill2;
			auto appServicePair1 = std::make_pair(appID3, allServicesToFill[i]);

			REQUIRE(definitions[appServicePair1].size() == numOfMessages);
			for (uint8_t j = 0; j < numOfMessages; j++) {
				REQUIRE(std::find(definitions[appServicePair1].begin(),
				                  definitions[appServicePair1].end(),
				                  messages[j]) != definitions[appServicePair1].end());
			}
		}

		ServiceTests::reset();
	}
}

TEST_CASE("Report the Application Process Configuration content") {
	realTimeForwarding.applicationProcessConfiguration.definitions.clear();

	SECTION("Valid reporting of the application process configuration content") {
		constexpr uint8_t hostingApplicationServices = 3;
		Message request(RealTimeForwardingControlService::ServiceType, RealTimeForwardingControlService::MessageType::ReportAppProcessConfigurationContent, Message::TC, ApplicationId);
		initializeAppProcessForwardControlConfiguration();
		forwardConfigurationContentReport();

		MessageParser::execute(request);

		CHECK(ServiceTests::count() == 1);
		Message report = ServiceTests::get(0);
		REQUIRE(report.serviceType == RealTimeForwardingControlService::ServiceType);
		REQUIRE(report.messageType == RealTimeForwardingControlService::MessageType::AppProcessConfigurationContentReport);
		REQUIRE(report.readUint8() == 3);            // num of applications

		// Application 1
		REQUIRE(report.read<ApplicationProcessId>() == 1); // applicationID
		REQUIRE(report.readUint8() == hostingApplicationServices); // num of services
		REQUIRE(report.readUint8() == 3);            // service 1
		REQUIRE(report.readUint8() == 2);            // num of messages
		REQUIRE(report.readUint8() == ForwardingAndPacketHelper::messages1[0]); // message 1
		REQUIRE(report.readUint8() == ForwardingAndPacketHelper::messages1[1]); // message 2
		REQUIRE(report.readUint8() == 5);            // service 2
		REQUIRE(report.readUint8() == 2);            // num of messages
		REQUIRE(report.readUint8() == ForwardingAndPacketHelper::messages1[0]); // message 1
		REQUIRE(report.readUint8() == ForwardingAndPacketHelper::messages1[1]); // message 1
		checkForwardedConfigurationContentReport(report);

		// Application 2
		REQUIRE(report.read<ApplicationProcessId>() == 2); // applicationID
		REQUIRE(report.readUint8() == 2);            // num of services
		REQUIRE(report.readUint8() == 3);            // service 1
		REQUIRE(report.readUint8() == 2);            // num of messages
		REQUIRE(report.readUint8() == ForwardingAndPacketHelper::messages1[0]); // message 1
		REQUIRE(report.readUint8() == ForwardingAndPacketHelper::messages1[1]); // message 2
		REQUIRE(report.readUint8() == 5);            // service 2
		REQUIRE(report.readUint8() == 2);            // num of messages
		REQUIRE(report.readUint8() == ForwardingAndPacketHelper::messages1[0]); // message 1
		REQUIRE(report.readUint8() == ForwardingAndPacketHelper::messages1[1]); // message 1

		// Application 3
		REQUIRE(report.read<ApplicationProcessId>() == 3); // applicationID
		REQUIRE(report.readUint8() == 2);            // num of services
		REQUIRE(report.readUint8() == 3);            // service 1
		REQUIRE(report.readUint8() == 2);            // num of messages
		REQUIRE(report.readUint8() == ForwardingAndPacketHelper::messages1[0]); // message 1
		REQUIRE(report.readUint8() == ForwardingAndPacketHelper::messages1[1]); // message 2
		REQUIRE(report.readUint8() == 5);            // service 2
		REQUIRE(report.readUint8() == 2);            // num of messages
		REQUIRE(report.readUint8() == ForwardingAndPacketHelper::messages1[0]); // message 1
		REQUIRE(report.readUint8() == ForwardingAndPacketHelper::messages1[1]); // message 1

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("Valid reporting of the application process configuration content 2") {
		Message request(RealTimeForwardingControlService::ServiceType, RealTimeForwardingControlService::MessageType::ReportAppProcessConfigurationContent, Message::TC, ApplicationId);

		for (auto appID: ForwardingAndPacketHelper::applications) {
			for (auto serviceType: ForwardingAndPacketHelper::allServices) {
				auto appServicePair = std::make_pair(appID, serviceType);
				for (auto& message: AllReportTypes::findReportTypes(serviceType)) {
					realTimeForwarding.applicationProcessConfiguration.definitions[appServicePair].push_back(message);
				}
			}
		}

		MessageParser::execute(request);

		CHECK(ServiceTests::count() == 1);
		Message report = ServiceTests::get(0);
		REQUIRE(report.serviceType == RealTimeForwardingControlService::ServiceType);
		REQUIRE(report.messageType == RealTimeForwardingControlService::MessageType::AppProcessConfigurationContentReport);
		REQUIRE(report.readUint8() == 1);

		uint8_t numOfServices = sizeof(ForwardingAndPacketHelper::allServices)/sizeof(uint8_t);
		for (auto appID: ForwardingAndPacketHelper::applications) {
			REQUIRE(report.read<ApplicationProcessId>() == appID);
			REQUIRE(report.readUint8() == numOfServices);

			for (auto serviceType: ForwardingAndPacketHelper::allServices) {
				REQUIRE(report.readUint8() == serviceType);
				REQUIRE(report.readUint8() == AllReportTypes::findReportTypes(serviceType).size());
				for (auto& message: AllReportTypes::findReportTypes(serviceType)) {
					REQUIRE(report.readUint8() == message);
				}
			}
		}

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("Application process ID that does not fit in 8 bits") {
		Message request(RealTimeForwardingControlService::ServiceType, RealTimeForwardingControlService::MessageType::ReportAppProcessConfigurationContent, Message::TC, ApplicationId);

		constexpr ApplicationProcessId WideApplicationID = std::numeric_limits<uint8_t>::max() + 1;
		for (auto serviceType: ForwardingAndPacketHelper::allServices) {
			realTimeForwarding.applicationProcessConfiguration.definitions[std::make_pair(WideApplicationID, serviceType)].push_back(
			    ForwardingAndPacketHelper::messages1[0]);
		}
		forwardConfigurationContentReport();

		MessageParser::execute(request);

		constexpr uint8_t ExpectedReports = 1;
		constexpr uint8_t NumOfApplications = 2;
		constexpr uint8_t hostingApplicationServices = 1;
		CHECK(ServiceTests::count() == ExpectedReports);
		Message report = ServiceTests::get(0);
		REQUIRE(report.readUint8() == NumOfApplications);
		REQUIRE(report.read<ApplicationProcessId>() == ApplicationId);
		REQUIRE(report.readUint8() == hostingApplicationServices);
		checkForwardedConfigurationContentReport(report);
		REQUIRE(report.read<ApplicationProcessId>() == WideApplicationID);
		REQUIRE(report.readUint8() == std::size(ForwardingAndPacketHelper::allServices));

		ServiceTests::reset();
		Services.reset();
	}
}

TEST_CASE("A report type missing from the application process configuration is not released") {
	constexpr uint64_t releasedReports = 0;
	Message request(TestService::ServiceType, TestService::MessageType::AreYouAliveTest, Message::TC, ApplicationId);
	const Message deleteRequest(RealTimeForwardingControlService::ServiceType,
	                            RealTimeForwardingControlService::MessageType::DeleteReportTypesFromAppProcessConfiguration,
	                            Message::TC, ApplicationId);
	realTimeForwarding.applicationProcessConfiguration.deleteReportType(deleteRequest, ApplicationId, TestService::ServiceType,
	                                                                    TestService::MessageType::AreYouAliveTestReport);

	MessageParser::execute(request);

	CHECK(ServiceTests::count() == releasedReports);

	ServiceTests::reset();
	Services.reset();
}
