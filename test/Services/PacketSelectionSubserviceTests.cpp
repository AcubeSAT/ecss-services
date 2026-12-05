#include <iterator>
#include <limits>
#include <string_view>
#include "Message.hpp"
#include "ServiceTests.hpp"
#include "Services/ParameterStatisticsService.hpp"
#include "Services/StorageAndRetrievalService.hpp"
#include "catch2/catch_all.hpp"
#include "ForwardingAndPacketHelper.hpp"

StorageAndRetrievalService& storageAndRetrieval1 = Services.storageAndRetrieval;
PacketSelectionSubservice& packetSelection = storageAndRetrieval1.packetSelection;

String<ECSSPacketStoreIdSize> addPacketStoreToPacketSelection(uint8_t nameSuffix = '1') {
	constexpr std::string_view NamePrefix = "ps";
	uint8_t packetStoreData[ECSSPacketStoreIdSize] = {};
	std::copy(NamePrefix.begin(), NamePrefix.end(), packetStoreData);
	packetStoreData[NamePrefix.size()] = nameSuffix;

	String<ECSSPacketStoreIdSize> packetStoreID(packetStoreData);
	storageAndRetrieval1.addPacketStore(packetStoreID, PacketStore());
	return packetStoreID;
}

/**
 * Empties the packet stores with their configurations and resets the services.
 */
void resetPacketSelection() {
	storageAndRetrieval1.resetPacketStores();
	REQUIRE(packetSelection.packetStoreAppProcessConfig.empty());
	ServiceTests::reset();
}

TEST_CASE("Add report types to the packet selection subservice") {
	SECTION("Successful addition of report types to the Application Process Configuration") {
		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::AddReportTypesToAppProcessConfiguration,
		                Message::TC, ApplicationId);

		auto packetStoreID = addPacketStoreToPacketSelection();
		request.appendFixedString(packetStoreID);
		ForwardingAndPacketHelper::validReportTypes(request);

		MessageParser::execute(request);

		constexpr size_t numOfPacketStores = 1;
		CHECK(ServiceTests::count() == 0);
		REQUIRE(packetSelection.packetStoreAppProcessConfig.size() == numOfPacketStores);
		auto& definitions = packetSelection.packetStoreAppProcessConfig[packetStoreID].definitions;

		for (auto appID: ForwardingAndPacketHelper::applications) {
			for (uint8_t serviceIndex = 0; serviceIndex < std::size(ForwardingAndPacketHelper::services); serviceIndex++) {
				auto appServicePair = std::make_pair(appID, ForwardingAndPacketHelper::services[serviceIndex]);
				const auto messages = ForwardingAndPacketHelper::messagesOfService(serviceIndex);
				const auto definition = definitions.find(appServicePair);
				REQUIRE(definition != definitions.end());
				const auto& reportTypes = definition->second;
				REQUIRE(reportTypes.size() == messages.size());

				for (auto messageType: messages) {
					REQUIRE(std::find(reportTypes.begin(), reportTypes.end(), messageType) != reportTypes.end());
				}
			}
		}

		resetPacketSelection();
	}

	SECTION("Requested packet store, not present in the storage and retrieval subservice") {
		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::AddReportTypesToAppProcessConfiguration,
		                Message::TC, ApplicationId);

		const uint8_t packetStoreData[ECSSPacketStoreIdSize] = {};
		String<ECSSPacketStoreIdSize> nonExistentPacketStoreID(packetStoreData);
		request.appendFixedString(nonExistentPacketStoreID);
		ForwardingAndPacketHelper::validReportTypes(request);

		MessageParser::execute(request);

		constexpr uint8_t expectedErrors = 1;
		CHECK(ServiceTests::count() == expectedErrors);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::NonExistingPacketStore) == expectedErrors);
		REQUIRE(packetSelection.packetStoreAppProcessConfig.empty());

		resetPacketSelection();
	}

	SECTION("Requested Application Process is not controlled by the service") {
		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::AddReportTypesToAppProcessConfiguration,
		                Message::TC, ApplicationId);

		constexpr uint8_t numOfApplications = 1;
		const ApplicationProcessId notControlledApplicationID = ApplicationId + 1;
		auto packetStoreID = addPacketStoreToPacketSelection();
		request.appendFixedString(packetStoreID);
		request.appendUint8(numOfApplications);
		request.append<ApplicationProcessId>(notControlledApplicationID);
		request.appendUint8(ForwardingAndPacketHelper::AllServiceTypes);
		MessageParser::execute(request);

		constexpr uint8_t expectedErrors = 1;
		constexpr size_t numOfPacketStores = 1;
		CHECK(ServiceTests::count() == expectedErrors);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::ExecutionStartErrorType::NotControlledApplication) == expectedErrors);
		REQUIRE(packetSelection.packetStoreAppProcessConfig.size() == numOfPacketStores);

		resetPacketSelection();
	}

	SECTION("The application process that hosts the subservice is controlled without being added") {
		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::AddReportTypesToAppProcessConfiguration,
		                Message::TC, ApplicationId);

		constexpr uint8_t numOfApplications = 1;
		auto packetStoreID = addPacketStoreToPacketSelection();
		request.appendFixedString(packetStoreID);
		request.appendUint8(numOfApplications);
		request.append<ApplicationProcessId>(ApplicationId);
		request.appendUint8(ForwardingAndPacketHelper::AllServiceTypes);

		auto& configuration = packetSelection.packetStoreAppProcessConfig[packetStoreID];
		REQUIRE(not configuration.isApplicationEnabled(ApplicationId));

		MessageParser::execute(request);

		CHECK(ServiceTests::count() == 0);
		REQUIRE(configuration.isApplicationEnabled(ApplicationId));

		resetPacketSelection();
	}

	SECTION("Report types of existing service types, with the max service types reached") {
		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::AddReportTypesToAppProcessConfiguration,
		                Message::TC, ApplicationId);

		constexpr ApplicationProcessId applicationID = ApplicationId;
		auto packetStoreID = addPacketStoreToPacketSelection();
		request.appendFixedString(packetStoreID);
		ForwardingAndPacketHelper::validReportTypes(request);

		auto& definitions = packetSelection.packetStoreAppProcessConfig[packetStoreID].definitions;
		for (auto serviceType: ForwardingAndPacketHelper::allServices) {
			definitions.insert({std::make_pair(applicationID, serviceType), {}});
		}
		CHECK(definitions.size() == ECSSMaxServiceTypeDefinitions);

		MessageParser::execute(request);

		CHECK(ServiceTests::count() == 0);
		REQUIRE(definitions.size() == ECSSMaxServiceTypeDefinitions);
		REQUIRE(definitions[std::make_pair(applicationID, ForwardingAndPacketHelper::services[0])].size() == std::size(ForwardingAndPacketHelper::messages1));
		REQUIRE(definitions[std::make_pair(applicationID, ForwardingAndPacketHelper::services[1])].size() == std::size(ForwardingAndPacketHelper::messages2));

		resetPacketSelection();
	}

	SECTION("Max service types already reached") {
		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::AddReportTypesToAppProcessConfiguration,
		                Message::TC, ApplicationId);

		constexpr ApplicationProcessId applicationID = ApplicationId;
		constexpr uint8_t freeServiceTypeSlots = 1;

		auto packetStoreID = addPacketStoreToPacketSelection();
		request.appendFixedString(packetStoreID);
		ForwardingAndPacketHelper::validReportTypes(request);

		auto& configuration = packetSelection.packetStoreAppProcessConfig[packetStoreID];
		ForwardingAndPacketHelper::addUnusedServiceTypes(configuration, applicationID, ECSSMaxServiceTypeDefinitions - freeServiceTypeSlots);
		CHECK(configuration.definitions.size() == ECSSMaxServiceTypeDefinitions - freeServiceTypeSlots);

		MessageParser::execute(request);

		const auto expectedErrors = std::size(ForwardingAndPacketHelper::messages2);
		CHECK(ServiceTests::count() == expectedErrors);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::ExecutionStartErrorType::MaxServiceTypesReached) == expectedErrors);
		REQUIRE(configuration.definitions.size() == ECSSMaxServiceTypeDefinitions);

		resetPacketSelection();
	}

	SECTION("Report type of an already added service type, after the max service types are reached") {
		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::AddReportTypesToAppProcessConfiguration,
		                Message::TC, ApplicationId);

		constexpr ApplicationProcessId applicationID = ApplicationId;
		constexpr uint8_t freeServiceTypeSlots = 1;
		constexpr uint8_t numOfApplications = 1;
		constexpr uint8_t numOfServices = 2;
		constexpr uint8_t numOfMessages = 1;
		const ServiceTypeNum newServiceType = ForwardingAndPacketHelper::services[0];
		const ServiceTypeNum existingServiceType = ForwardingAndPacketHelper::services[1];

		auto packetStoreID = addPacketStoreToPacketSelection();

		auto& configuration = packetSelection.packetStoreAppProcessConfig[packetStoreID];
		configuration.definitions[std::make_pair(applicationID, existingServiceType)].push_back(ForwardingAndPacketHelper::messages2[0]);
		ForwardingAndPacketHelper::addUnusedServiceTypes(configuration, applicationID, ECSSMaxServiceTypeDefinitions - freeServiceTypeSlots);
		REQUIRE(configuration.definitions.size() == ECSSMaxServiceTypeDefinitions - freeServiceTypeSlots);

		request.appendFixedString(packetStoreID);
		request.appendUint8(numOfApplications);
		request.append<ApplicationProcessId>(applicationID);
		request.appendUint8(numOfServices);
		request.append<ServiceTypeNum>(newServiceType); // reaches the maximum
		request.appendUint8(numOfMessages);
		request.append<MessageTypeNum>(ForwardingAndPacketHelper::messages1[0]);
		request.append<ServiceTypeNum>(existingServiceType);
		request.appendUint8(numOfMessages);
		request.append<MessageTypeNum>(ForwardingAndPacketHelper::messages2[1]);

		MessageParser::execute(request);

		CHECK(ServiceTests::count() == 0);
		CHECK(configuration.isReportTypeAdded(applicationID, newServiceType, ForwardingAndPacketHelper::messages1[0]));
		CHECK(configuration.isReportTypeAdded(applicationID, existingServiceType, ForwardingAndPacketHelper::messages2[1]));

		resetPacketSelection();
	}

	SECTION("All report types already allowed") {
		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::AddReportTypesToAppProcessConfiguration,
		                Message::TC, ApplicationId);

		constexpr ApplicationProcessId applicationID = ApplicationId;
		const ServiceTypeNum serviceType = ForwardingAndPacketHelper::services[0];
		auto packetStoreID = addPacketStoreToPacketSelection();
		request.appendFixedString(packetStoreID);
		ForwardingAndPacketHelper::validReportTypes(request);

		auto& definitions = packetSelection.packetStoreAppProcessConfig[packetStoreID].definitions;
		for (auto message: AllReportTypes::findReportTypes(serviceType)) {
			definitions[std::make_pair(applicationID, serviceType)].push_back(message);
		}

		MessageParser::execute(request);

		const auto expectedErrors = std::size(ForwardingAndPacketHelper::messages1);
		CHECK(ServiceTests::count() == expectedErrors);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::ExecutionStartErrorType::MaxReportTypesReached) == expectedErrors);
		REQUIRE(definitions[std::make_pair(applicationID, serviceType)].size() == AllReportTypes::findReportTypes(serviceType).size());

		resetPacketSelection();
	}

	SECTION("Max report types already reached") {
		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::AddReportTypesToAppProcessConfiguration,
		                Message::TC, ApplicationId);

		constexpr ApplicationProcessId applicationID = ApplicationId;
		constexpr uint8_t freeReportTypeSlots = 1;
		const ServiceTypeNum serviceType1 = ForwardingAndPacketHelper::services[0];
		const ServiceTypeNum serviceType2 = ForwardingAndPacketHelper::services[1];

		auto packetStoreID = addPacketStoreToPacketSelection();
		request.appendFixedString(packetStoreID);
		ForwardingAndPacketHelper::validReportTypes(request);

		auto& definitions = packetSelection.packetStoreAppProcessConfig[packetStoreID].definitions;

		auto appServicePair1 = std::make_pair(applicationID, serviceType1);
		auto appServicePair2 = std::make_pair(applicationID, serviceType2);
		REQUIRE(definitions[appServicePair1].empty());
		REQUIRE(definitions[appServicePair2].empty());

		const auto numOfMessages1 = AllReportTypes::findReportTypes(serviceType1).size();
		const auto numOfMessages2 = AllReportTypes::findReportTypes(serviceType2).size();

		ForwardingAndPacketHelper::addUnusedMessageTypes(definitions[appServicePair1], numOfMessages1 - freeReportTypeSlots);
		ForwardingAndPacketHelper::addUnusedMessageTypes(definitions[appServicePair2], numOfMessages2 - freeReportTypeSlots);
		REQUIRE(definitions[appServicePair1].size() == numOfMessages1 - freeReportTypeSlots);
		REQUIRE(definitions[appServicePair2].size() == numOfMessages2 - freeReportTypeSlots);

		MessageParser::execute(request);

		const auto expectedErrors = (std::size(ForwardingAndPacketHelper::messages1) - freeReportTypeSlots) +
		                            (std::size(ForwardingAndPacketHelper::messages2) - freeReportTypeSlots);
		CHECK(ServiceTests::count() == expectedErrors);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::ExecutionStartErrorType::MaxReportTypesReached) == expectedErrors);
		REQUIRE(definitions.size() == std::size(ForwardingAndPacketHelper::services));
		REQUIRE(definitions[appServicePair1].size() == numOfMessages1);
		REQUIRE(definitions[appServicePair2].size() == numOfMessages2);

		resetPacketSelection();
	}

	SECTION("Requested addition of duplicate report type definitions") {
		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::AddReportTypesToAppProcessConfiguration,
		                Message::TC, ApplicationId);

		auto packetStoreID = addPacketStoreToPacketSelection();
		request.appendFixedString(packetStoreID);
		ForwardingAndPacketHelper::duplicateReportTypes(request);

		MessageParser::execute(request);

		constexpr size_t reportTypesPerService = 1;
		CHECK(ServiceTests::count() == 0);
		auto& definitions = packetSelection.packetStoreAppProcessConfig[packetStoreID].definitions;
		REQUIRE(definitions.size() == std::size(ForwardingAndPacketHelper::services));

		for (auto appID: ForwardingAndPacketHelper::applications) {
			for (auto& serviceType: ForwardingAndPacketHelper::services) {
				auto appServicePair = std::make_pair(appID, serviceType);
				const auto definition = definitions.find(appServicePair);
				REQUIRE(definition != definitions.end());
				const auto& reportTypes = definition->second;
				REQUIRE(reportTypes.size() == reportTypesPerService);
				REQUIRE(std::find(reportTypes.begin(), reportTypes.end(), ForwardingAndPacketHelper::messages1[0]) != reportTypes.end());
			}
		}

		resetPacketSelection();
	}

	SECTION("Valid and invalid application-related requests combined") {
		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::AddReportTypesToAppProcessConfiguration,
		                Message::TC, ApplicationId);

		const ApplicationProcessId applicationID1 = ForwardingAndPacketHelper::validInvalidApplications[0];
		const ApplicationProcessId applicationID3 = ForwardingAndPacketHelper::validInvalidApplications[2];
		constexpr uint8_t freeServiceTypeSlots = 1;
		constexpr uint8_t notControlledApplications = 1;

		auto packetStoreID = addPacketStoreToPacketSelection();
		packetSelection.controlledApplications.push_back(applicationID3);
		request.appendFixedString(packetStoreID);
		ForwardingAndPacketHelper::validInvalidReportTypes(request);

		auto& configuration = packetSelection.packetStoreAppProcessConfig[packetStoreID];
		ForwardingAndPacketHelper::addUnusedServiceTypes(configuration, applicationID3, ECSSMaxServiceTypeDefinitions - freeServiceTypeSlots);
		CHECK(configuration.definitions.size() == ECSSMaxServiceTypeDefinitions - freeServiceTypeSlots);

		MessageParser::execute(request);

		constexpr auto notControlledReportTypes = ForwardingAndPacketHelper::ReportTypesOfServices;
		const auto reportTypesWithoutServiceTypeSlot = std::size(ForwardingAndPacketHelper::messages2);
		const uint8_t servicesWithOneReportType = ForwardingAndPacketHelper::countServicesWithOneReportType();
		CHECK(ServiceTests::count() == notControlledReportTypes + reportTypesWithoutServiceTypeSlot + servicesWithOneReportType);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::ExecutionStartErrorType::NotControlledApplication) == notControlledReportTypes);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::ExecutionStartErrorType::MaxServiceTypesReached) == reportTypesWithoutServiceTypeSlot);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::ExecutionStartErrorType::MaxReportTypesReached) == servicesWithOneReportType);

		const auto controlledApplications = std::size(ForwardingAndPacketHelper::validInvalidApplications) - notControlledApplications;
		auto& definitions = configuration.definitions;
		REQUIRE(definitions.size() == controlledApplications * ECSSMaxServiceTypeDefinitions);
		for (auto serviceType: ForwardingAndPacketHelper::allServices) {
			REQUIRE(definitions.find(std::make_pair(applicationID1, serviceType)) != definitions.end());
		}

		resetPacketSelection();
	}

	SECTION("Valid addition of all report types of a specified service type") {
		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::AddReportTypesToAppProcessConfiguration,
		                Message::TC, ApplicationId);

		constexpr ApplicationProcessId applicationID1 = ApplicationId;
		auto packetStoreID = addPacketStoreToPacketSelection();
		request.appendFixedString(packetStoreID);
		ForwardingAndPacketHelper::validAllReportsOfService(request);

		MessageParser::execute(request);

		CHECK(ServiceTests::count() == 0);
		auto& definitions = packetSelection.packetStoreAppProcessConfig[packetStoreID].definitions;
		for (auto serviceType: ForwardingAndPacketHelper::services) {
			REQUIRE(definitions[std::make_pair(applicationID1, serviceType)].size() ==
			        AllReportTypes::findReportTypes(serviceType).size());
		}

		resetPacketSelection();
	}

	SECTION("Addition of all report types of a service type, combined with invalid requests") {
		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::AddReportTypesToAppProcessConfiguration,
		                Message::TC, ApplicationId);

		const ApplicationProcessId applicationID1 = ForwardingAndPacketHelper::validInvalidApplications[0];
		const ApplicationProcessId applicationID2 = ForwardingAndPacketHelper::validInvalidApplications[1];

		auto packetStoreID = addPacketStoreToPacketSelection();
		packetSelection.controlledApplications.push_back(applicationID2);
		request.appendFixedString(packetStoreID);
		ForwardingAndPacketHelper::validInvalidAllReportsOfService(request);

		MessageParser::execute(request);

		constexpr auto notControlledReportTypes = ForwardingAndPacketHelper::ReportTypesOfServices;
		CHECK(ServiceTests::count() == notControlledReportTypes);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::ExecutionStartErrorType::NotControlledApplication) == notControlledReportTypes);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::ExecutionStartErrorType::MaxServiceTypesReached) == 0);

		auto& configuration = packetSelection.packetStoreAppProcessConfig[packetStoreID];
		auto& definitions = configuration.definitions;
		REQUIRE(definitions.size() == ECSSMaxServiceTypeDefinitions + std::size(ForwardingAndPacketHelper::services));

		REQUIRE(configuration.countServicesOfApplication(applicationID1) == ECSSMaxServiceTypeDefinitions);
		REQUIRE(configuration.countServicesOfApplication(applicationID2) == std::size(ForwardingAndPacketHelper::services));

		for (auto& serviceType: ForwardingAndPacketHelper::allServices) {
			REQUIRE(definitions[std::make_pair(applicationID1, serviceType)].size() ==
			        AllReportTypes::findReportTypes(serviceType).size());
		}
		for (auto& serviceType: ForwardingAndPacketHelper::services) {
			REQUIRE(definitions[std::make_pair(applicationID2, serviceType)].size() ==
			        AllReportTypes::findReportTypes(serviceType).size());
		}

		resetPacketSelection();
	}

	SECTION("Valid addition of all report types of an application process") {
		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::AddReportTypesToAppProcessConfiguration,
		                Message::TC, ApplicationId);

		constexpr ApplicationProcessId applicationID1 = ApplicationId;
		auto packetStoreID = addPacketStoreToPacketSelection();
		request.appendFixedString(packetStoreID);
		ForwardingAndPacketHelper::validAllReportsOfApp(request);

		MessageParser::execute(request);

		CHECK(ServiceTests::count() == 0);
		auto& definitions = packetSelection.packetStoreAppProcessConfig[packetStoreID].definitions;
		REQUIRE(definitions.size() == ECSSMaxServiceTypeDefinitions);

		for (auto serviceType: ForwardingAndPacketHelper::allServices) {
			REQUIRE(std::equal(definitions[std::make_pair(applicationID1, serviceType)].begin(),
			                   definitions[std::make_pair(applicationID1, serviceType)].end(),
			                   AllReportTypes::findReportTypes(serviceType).begin()));
		}

		resetPacketSelection();
	}

	SECTION("Addition of all report types of an application process, combined with invalid request") {
		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::AddReportTypesToAppProcessConfiguration,
		                Message::TC, ApplicationId);

		const ApplicationProcessId applicationID2 = ForwardingAndPacketHelper::validInvalidApplications[1];

		auto packetStoreID = addPacketStoreToPacketSelection();
		packetSelection.controlledApplications.push_back(applicationID2);
		request.appendFixedString(packetStoreID);
		ForwardingAndPacketHelper::validInvalidAllReportsOfApp(request);

		MessageParser::execute(request);

		constexpr uint8_t notControlledApplications = 1;
		constexpr auto notControlledReportTypes = ForwardingAndPacketHelper::ReportTypesOfServices;
		CHECK(ServiceTests::count() == notControlledReportTypes);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::ExecutionStartErrorType::NotControlledApplication) == notControlledReportTypes);
		auto& definitions = packetSelection.packetStoreAppProcessConfig[packetStoreID].definitions;

		const auto controlledApplications = std::size(ForwardingAndPacketHelper::validInvalidApplications) - notControlledApplications;
		REQUIRE(definitions.size() == controlledApplications * ECSSMaxServiceTypeDefinitions);

		resetPacketSelection();
	}

	SECTION("Requesting all report types of a service type again") {
		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::AddReportTypesToAppProcessConfiguration,
		                Message::TC, ApplicationId);

		constexpr ApplicationProcessId applicationID = ApplicationId;
		auto packetStoreID = addPacketStoreToPacketSelection();
		request.appendFixedString(packetStoreID);
		ForwardingAndPacketHelper::validAllReportsOfService(request);

		MessageParser::execute(request);
		request.resetRead();
		MessageParser::execute(request);

		CHECK(ServiceTests::count() == 0);
		auto& definitions = packetSelection.packetStoreAppProcessConfig[packetStoreID].definitions;
		for (auto serviceType: ForwardingAndPacketHelper::services) {
			REQUIRE(definitions[std::make_pair(applicationID, serviceType)].size() ==
			        AllReportTypes::findReportTypes(serviceType).size());
		}

		resetPacketSelection();
	}

	SECTION("Requesting all report types of a service type replaces its definition") {
		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::AddReportTypesToAppProcessConfiguration,
		                Message::TC, ApplicationId);

		constexpr ApplicationProcessId applicationID = ApplicationId;
		constexpr MessageTypeNum meaninglessMessageType = ForwardingAndPacketHelper::FirstUnusedMessageType;
		constexpr uint8_t numOfApplications = 1;
		constexpr uint8_t numOfServices = 1;
		const ServiceTypeNum serviceType = ForwardingAndPacketHelper::services[0];

		auto packetStoreID = addPacketStoreToPacketSelection();
		auto& configuration = packetSelection.packetStoreAppProcessConfig[packetStoreID];
		configuration.definitions[std::make_pair(applicationID, serviceType)].push_back(meaninglessMessageType);

		request.appendFixedString(packetStoreID);
		request.appendUint8(numOfApplications);
		request.append<ApplicationProcessId>(applicationID);
		request.appendUint8(numOfServices);
		request.append<ServiceTypeNum>(serviceType);
		request.appendUint8(ForwardingAndPacketHelper::AllMessageTypes);

		MessageParser::execute(request);

		CHECK(ServiceTests::count() == 0);
		CHECK(not configuration.isReportTypeAdded(applicationID, serviceType, meaninglessMessageType));
		REQUIRE(configuration.countReportsOfService(applicationID, serviceType) ==
		        AllReportTypes::findReportTypes(serviceType).size());

		resetPacketSelection();
	}

	SECTION("Requesting all report types of an application process again") {
		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::AddReportTypesToAppProcessConfiguration,
		                Message::TC, ApplicationId);

		auto packetStoreID = addPacketStoreToPacketSelection();
		request.appendFixedString(packetStoreID);
		ForwardingAndPacketHelper::validAllReportsOfApp(request);

		MessageParser::execute(request);
		request.resetRead();
		MessageParser::execute(request);

		CHECK(ServiceTests::count() == 0);
		REQUIRE(packetSelection.packetStoreAppProcessConfig[packetStoreID].definitions.size() == ECSSMaxServiceTypeDefinitions);

		resetPacketSelection();
	}

	SECTION("Requested service type that does not exist, with explicit message types") {
		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::AddReportTypesToAppProcessConfiguration,
		                Message::TC, ApplicationId);

		constexpr ApplicationProcessId applicationID = ApplicationId;
		constexpr ServiceTypeNum nonExistentServiceType = ForwardingAndPacketHelper::FirstUnusedServiceType;
		constexpr uint8_t numOfApplications = 1;
		const ServiceTypeNum validServiceType = ForwardingAndPacketHelper::services[0];
		const ServiceTypeNum requestedServiceTypes[] = {nonExistentServiceType, validServiceType};

		auto packetStoreID = addPacketStoreToPacketSelection();
		request.appendFixedString(packetStoreID);

		request.appendUint8(numOfApplications);
		request.append<ApplicationProcessId>(applicationID);
		request.appendUint8(std::size(requestedServiceTypes));
		for (auto serviceType: requestedServiceTypes) {
			request.append<ServiceTypeNum>(serviceType);
			request.appendUint8(std::size(ForwardingAndPacketHelper::messages1));
			for (auto messageType: ForwardingAndPacketHelper::messages1) {
				request.append<MessageTypeNum>(messageType);
			}
		}

		MessageParser::execute(request);

		constexpr uint8_t rejectedServiceTypes = 1;
		const auto expectedErrors = std::size(ForwardingAndPacketHelper::messages1);
		CHECK(ServiceTests::count() == expectedErrors);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::ExecutionStartErrorType::NonExistentServiceTypeDefinition) == expectedErrors);

		auto& definitions = packetSelection.packetStoreAppProcessConfig[packetStoreID].definitions;
		REQUIRE(definitions.size() == std::size(requestedServiceTypes) - rejectedServiceTypes);
		REQUIRE(definitions.find(std::make_pair(applicationID, nonExistentServiceType)) == definitions.end());
		REQUIRE(definitions[std::make_pair(applicationID, validServiceType)].size() == std::size(ForwardingAndPacketHelper::messages1));

		resetPacketSelection();
	}

	SECTION("Requested service type that does not exist, asking for all message types to be added (N3 = 0)") {
		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::AddReportTypesToAppProcessConfiguration,
		                Message::TC, ApplicationId);

		constexpr ApplicationProcessId applicationID = ApplicationId;
		constexpr ServiceTypeNum nonExistentServiceType = ForwardingAndPacketHelper::FirstUnusedServiceType;
		constexpr uint8_t numOfApplications = 1;
		constexpr uint8_t numOfServices = 1;

		auto packetStoreID = addPacketStoreToPacketSelection();
		request.appendFixedString(packetStoreID);

		request.appendUint8(numOfApplications);
		request.append<ApplicationProcessId>(applicationID);
		request.appendUint8(numOfServices);
		request.append<ServiceTypeNum>(nonExistentServiceType);
		request.appendUint8(ForwardingAndPacketHelper::AllMessageTypes);

		MessageParser::execute(request);

		constexpr uint8_t expectedErrors = 1;
		CHECK(ServiceTests::count() == expectedErrors);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::ExecutionStartErrorType::NonExistentServiceTypeDefinition) == expectedErrors);
		REQUIRE(packetSelection.packetStoreAppProcessConfig[packetStoreID].definitions.empty());

		resetPacketSelection();
	}
}

TEST_CASE("Delete report types from the packet selection subservice") {
	auto populatePacketSelection = [](const String<ECSSPacketStoreIdSize>& packetStoreID, ApplicationProcessId applicationID) {
		auto& definitions = packetSelection.packetStoreAppProcessConfig[packetStoreID].definitions;
		for (uint8_t serviceIndex = 0; serviceIndex < std::size(ForwardingAndPacketHelper::services); serviceIndex++) {
			ServiceTypeNum serviceType = ForwardingAndPacketHelper::services[serviceIndex];
			const auto messages = ForwardingAndPacketHelper::messagesOfService(serviceIndex);
			for (auto messageType: messages) {
				definitions[std::make_pair(applicationID, serviceType)].push_back(messageType);
			}
		}
	};

	SECTION("Requested packet store, not present in the storage and retrieval subservice") {
		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::DeleteReportTypesFromAppProcessConfiguration,
		                Message::TC, ApplicationId);

		const uint8_t packetStoreData[ECSSPacketStoreIdSize] = {};
		String<ECSSPacketStoreIdSize> nonExistentPacketStoreID(packetStoreData);
		request.appendFixedString(nonExistentPacketStoreID);
		request.appendUint8(ForwardingAndPacketHelper::AllApplicationProcesses);

		MessageParser::execute(request);

		constexpr uint8_t expectedErrors = 1;
		CHECK(ServiceTests::count() == expectedErrors);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::ExecutionStartErrorType::NonExistingPacketStore) == expectedErrors);

		resetPacketSelection();
	}

	SECTION("Empty the application process storage-control configuration (N1 = 0)") {
		constexpr ApplicationProcessId applicationID = ApplicationId;
		auto packetStoreID = addPacketStoreToPacketSelection();
		populatePacketSelection(packetStoreID, applicationID);
		REQUIRE(packetSelection.packetStoreAppProcessConfig[packetStoreID].definitions.size() == std::size(ForwardingAndPacketHelper::services));

		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::DeleteReportTypesFromAppProcessConfiguration,
		                Message::TC, ApplicationId);
		request.appendFixedString(packetStoreID);
		request.appendUint8(ForwardingAndPacketHelper::AllApplicationProcesses);

		MessageParser::execute(request);

		CHECK(ServiceTests::count() == 0);
		REQUIRE(packetSelection.packetStoreAppProcessConfig[packetStoreID].definitions.empty());

		resetPacketSelection();
	}

	SECTION("Delete a report type, with a deletion resulting in an empty service type definition") {
		constexpr ApplicationProcessId applicationID = ApplicationId;
		constexpr uint8_t numOfApplications = 1;
		constexpr uint8_t numOfServices = 1;
		constexpr uint8_t numOfMessages = 1;
		auto packetStoreID = addPacketStoreToPacketSelection();
		populatePacketSelection(packetStoreID, applicationID);
		auto& definitions = packetSelection.packetStoreAppProcessConfig[packetStoreID].definitions;
		const ServiceTypeNum serviceType = ForwardingAndPacketHelper::services[0];
		auto appServicePair = std::make_pair(applicationID, serviceType);
		REQUIRE(definitions[appServicePair].size() == std::size(ForwardingAndPacketHelper::messages1));

		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::DeleteReportTypesFromAppProcessConfiguration,
		                Message::TC, ApplicationId);
		request.appendFixedString(packetStoreID);
		request.appendUint8(numOfApplications);
		request.append<ApplicationProcessId>(applicationID);
		request.appendUint8(numOfServices);
		request.append<ServiceTypeNum>(serviceType);
		request.appendUint8(numOfMessages);
		request.append<MessageTypeNum>(ForwardingAndPacketHelper::messages1[0]);

		MessageParser::execute(request);

		CHECK(ServiceTests::count() == 0);
		const auto definition = definitions.find(appServicePair);
		REQUIRE(definition != definitions.end());
		const auto& reportTypes = definition->second;
		REQUIRE(reportTypes.size() == std::size(ForwardingAndPacketHelper::messages1) - numOfMessages);
		REQUIRE(std::find(reportTypes.begin(), reportTypes.end(), ForwardingAndPacketHelper::messages1[1]) != reportTypes.end());

		Message secondRequest(StorageAndRetrievalService::ServiceType,
		                      StorageAndRetrievalService::MessageType::DeleteReportTypesFromAppProcessConfiguration,
		                      Message::TC, ApplicationId);
		secondRequest.appendFixedString(packetStoreID);
		secondRequest.appendUint8(numOfApplications);
		secondRequest.append<ApplicationProcessId>(applicationID);
		secondRequest.appendUint8(numOfServices);
		secondRequest.append<ServiceTypeNum>(serviceType);
		secondRequest.appendUint8(numOfMessages);
		secondRequest.append<MessageTypeNum>(ForwardingAndPacketHelper::messages1[1]);

		MessageParser::execute(secondRequest);

		CHECK(ServiceTests::count() == 0);
		REQUIRE(definitions.find(appServicePair) == definitions.end());
		REQUIRE(definitions.size() == std::size(ForwardingAndPacketHelper::services) - numOfServices);

		resetPacketSelection();
	}

	SECTION("Delete a whole service type definition (N3 = 0)") {
		constexpr ApplicationProcessId applicationID = ApplicationId;
		constexpr uint8_t numOfApplications = 1;
		constexpr uint8_t numOfServices = 1;
		auto packetStoreID = addPacketStoreToPacketSelection();
		populatePacketSelection(packetStoreID, applicationID);
		auto& definitions = packetSelection.packetStoreAppProcessConfig[packetStoreID].definitions;
		const ServiceTypeNum serviceType = ForwardingAndPacketHelper::services[0];

		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::DeleteReportTypesFromAppProcessConfiguration,
		                Message::TC, ApplicationId);
		request.appendFixedString(packetStoreID);
		request.appendUint8(numOfApplications);
		request.append<ApplicationProcessId>(applicationID);
		request.appendUint8(numOfServices);
		request.append<ServiceTypeNum>(serviceType);
		request.appendUint8(ForwardingAndPacketHelper::AllMessageTypes);

		MessageParser::execute(request);

		CHECK(ServiceTests::count() == 0);
		REQUIRE(definitions.find(std::make_pair(applicationID, serviceType)) == definitions.end());
		REQUIRE(definitions.size() == std::size(ForwardingAndPacketHelper::services) - numOfServices);

		resetPacketSelection();
	}

	SECTION("Delete a whole application process definition (N2 = 0)") {
		constexpr ApplicationProcessId applicationID = ApplicationId;
		constexpr ApplicationProcessId otherApplicationID = ApplicationId + 1;
		constexpr uint8_t numOfApplications = 1;
		constexpr ServiceTypeNum extraServiceTypes[] = {std::numeric_limits<ServiceTypeNum>::min(),
		                                                std::numeric_limits<ServiceTypeNum>::max()};
		auto packetStoreID = addPacketStoreToPacketSelection();
		populatePacketSelection(packetStoreID, applicationID);
		populatePacketSelection(packetStoreID, otherApplicationID);
		auto& configuration = packetSelection.packetStoreAppProcessConfig[packetStoreID];
		auto& definitions = configuration.definitions;
		for (auto serviceType: extraServiceTypes) {
			definitions.insert({std::make_pair(applicationID, serviceType), {}});
		}
		const auto otherApplicationDefinitions = std::size(ForwardingAndPacketHelper::services);
		REQUIRE(definitions.size() ==
		        std::size(ForwardingAndPacketHelper::services) + std::size(extraServiceTypes) + otherApplicationDefinitions);

		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::DeleteReportTypesFromAppProcessConfiguration,
		                Message::TC, ApplicationId);
		request.appendFixedString(packetStoreID);
		request.appendUint8(numOfApplications);
		request.append<ApplicationProcessId>(applicationID);
		request.appendUint8(ForwardingAndPacketHelper::AllServiceTypes);

		MessageParser::execute(request);

		CHECK(ServiceTests::count() == 0);
		CHECK(not configuration.isApplicationEnabled(applicationID));
		CHECK(configuration.isApplicationEnabled(otherApplicationID));
		REQUIRE(definitions.size() == otherApplicationDefinitions);

		resetPacketSelection();
	}

	SECTION("Deleting an application process without definitions, next to one that has them") {
		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::DeleteReportTypesFromAppProcessConfiguration,
		                Message::TC, ApplicationId);
		constexpr ApplicationProcessId configuredApplicationID = ApplicationId + 1;
		const ServiceTypeNum serviceType = ForwardingAndPacketHelper::services[0];
		ApplicationProcessConfiguration configuration;
		configuration.definitions.insert({std::make_pair(configuredApplicationID, serviceType), {}});

		configuration.deleteApplicationProcess(request, ApplicationId);

		constexpr uint8_t expectedErrors = 1;
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::ExecutionStartErrorType::NonExistentApplicationProcess) == expectedErrors);
		REQUIRE(configuration.isServiceAdded(configuredApplicationID, serviceType));
		REQUIRE(configuration.countServicesOfApplication(ApplicationId) == 0);

		resetPacketSelection();
	}

	SECTION("Requested deletions of non-existent definitions") {
		constexpr ApplicationProcessId applicationID = ApplicationId;
		constexpr ApplicationProcessId nonExistentApplicationID = ApplicationId + 1;
		constexpr ServiceTypeNum unconfiguredServiceType = ParameterStatisticsService::ServiceType;
		constexpr MessageTypeNum nonExistentMessageType = ForwardingAndPacketHelper::FirstUnusedMessageType;
		constexpr uint8_t numOfApplications = 2;
		constexpr uint8_t numOfServicesOfNonExistentApplication = 1;
		constexpr uint8_t numOfServices = 2;
		constexpr uint8_t numOfMessages = 1;

		auto packetStoreID = addPacketStoreToPacketSelection();
		populatePacketSelection(packetStoreID, applicationID);
		auto& definitions = packetSelection.packetStoreAppProcessConfig[packetStoreID].definitions;
		const ServiceTypeNum serviceType = ForwardingAndPacketHelper::services[0];

		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::DeleteReportTypesFromAppProcessConfiguration,
		                Message::TC, ApplicationId);
		request.appendFixedString(packetStoreID);
		request.appendUint8(numOfApplications);
		request.append<ApplicationProcessId>(nonExistentApplicationID);
		request.appendUint8(numOfServicesOfNonExistentApplication);
		request.append<ServiceTypeNum>(serviceType);
		request.appendUint8(std::size(ForwardingAndPacketHelper::messages1));
		for (auto messageType: ForwardingAndPacketHelper::messages1) {
			request.append<MessageTypeNum>(messageType);
		}
		request.append<ApplicationProcessId>(applicationID);
		request.appendUint8(numOfServices);
		request.append<ServiceTypeNum>(unconfiguredServiceType);
		request.appendUint8(ForwardingAndPacketHelper::AllMessageTypes);
		request.append<ServiceTypeNum>(serviceType);
		request.appendUint8(numOfMessages);
		request.append<MessageTypeNum>(nonExistentMessageType);

		MessageParser::execute(request);

		const auto nonExistentApplicationErrors = std::size(ForwardingAndPacketHelper::messages1);
		constexpr uint8_t nonExistentServiceTypeErrors = 1;
		constexpr uint8_t nonExistentReportTypeErrors = numOfMessages;
		CHECK(ServiceTests::count() == nonExistentApplicationErrors + nonExistentServiceTypeErrors + nonExistentReportTypeErrors);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::ExecutionStartErrorType::NonExistentApplicationProcess) == nonExistentApplicationErrors);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::ExecutionStartErrorType::NonExistentServiceTypeDefinition) == nonExistentServiceTypeErrors);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::ExecutionStartErrorType::NonExistentReportTypeDefinition) == nonExistentReportTypeErrors);
		REQUIRE(definitions.size() == std::size(ForwardingAndPacketHelper::services));
		REQUIRE(definitions[std::make_pair(applicationID, serviceType)].size() == std::size(ForwardingAndPacketHelper::messages1));

		resetPacketSelection();
	}

	SECTION("Deleting the last report type of a service type twice in one request") {
		constexpr ApplicationProcessId applicationID = ApplicationId;
		constexpr uint8_t numOfApplications = 1;
		constexpr uint8_t numOfServices = 1;
		constexpr uint8_t copiesOfReportType = 2;
		const ServiceTypeNum serviceType = ForwardingAndPacketHelper::services[0];
		const MessageTypeNum messageType = ForwardingAndPacketHelper::messages1[0];
		const ServiceTypeNum unaffectedServiceType = ForwardingAndPacketHelper::services[1];
		const MessageTypeNum unaffectedMessageType = ForwardingAndPacketHelper::messages2[0];

		auto packetStoreID = addPacketStoreToPacketSelection();
		auto& definitions = packetSelection.packetStoreAppProcessConfig[packetStoreID].definitions;
		definitions[std::make_pair(applicationID, serviceType)].push_back(messageType);
		definitions[std::make_pair(applicationID, unaffectedServiceType)].push_back(unaffectedMessageType);

		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::DeleteReportTypesFromAppProcessConfiguration,
		                Message::TC, ApplicationId);
		request.appendFixedString(packetStoreID);
		request.appendUint8(numOfApplications);
		request.append<ApplicationProcessId>(applicationID);
		request.appendUint8(numOfServices);
		request.append<ServiceTypeNum>(serviceType);
		request.appendUint8(copiesOfReportType);
		for (uint8_t copy = 0; copy < copiesOfReportType; copy++) {
			request.append<MessageTypeNum>(messageType);
		}

		MessageParser::execute(request);

		constexpr uint8_t expectedErrors = 1;
		constexpr size_t unaffectedDefinitions = 1;
		constexpr size_t unaffectedReportTypes = 1;
		CHECK(ServiceTests::count() == expectedErrors);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::ExecutionStartErrorType::NonExistentReportTypeDefinition) == expectedErrors);
		REQUIRE(definitions.size() == unaffectedDefinitions);
		const auto unaffectedDefinition = definitions.find(std::make_pair(applicationID, unaffectedServiceType));
		REQUIRE(unaffectedDefinition != definitions.end());
		REQUIRE(unaffectedDefinition->second.size() == unaffectedReportTypes);
		CHECK(unaffectedDefinition->second.front() == unaffectedMessageType);

		resetPacketSelection();
	}
}

TEST_CASE("Report the content of the application process storage-control configuration") {
	SECTION("Requested packet store, not present in the storage and retrieval subservice") {
		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::ReportApplicationProcess,
		                Message::TC, ApplicationId);

		const uint8_t packetStoreData[ECSSPacketStoreIdSize] = {};
		String<ECSSPacketStoreIdSize> nonExistentPacketStoreID(packetStoreData);
		request.appendFixedString(nonExistentPacketStoreID);

		MessageParser::execute(request);

		constexpr uint8_t expectedErrors = 1;
		CHECK(ServiceTests::count() == expectedErrors);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::ExecutionStartErrorType::NonExistingPacketStore) == expectedErrors);

		resetPacketSelection();
	}

	SECTION("Valid content report of the application process storage-control configuration") {
		Message addRequest(StorageAndRetrievalService::ServiceType,
		                   StorageAndRetrievalService::MessageType::AddReportTypesToAppProcessConfiguration,
		                   Message::TC, ApplicationId);

		constexpr ApplicationProcessId applicationID = ApplicationId;
		auto packetStoreID = addPacketStoreToPacketSelection();
		addRequest.appendFixedString(packetStoreID);
		ForwardingAndPacketHelper::validReportTypes(addRequest);
		MessageParser::execute(addRequest);
		CHECK(ServiceTests::count() == 0);

		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::ReportApplicationProcess,
		                Message::TC, ApplicationId);
		request.appendFixedString(packetStoreID);

		MessageParser::execute(request);

		constexpr uint8_t expectedReports = 1;
		CHECK(ServiceTests::count() == expectedReports);
		Message report = ServiceTests::get(0);
		REQUIRE(report.serviceType == StorageAndRetrievalService::ServiceType);
		REQUIRE(report.messageType == StorageAndRetrievalService::MessageType::ApplicationProcessReport);

		CHECK(report.readFixedString<ECSSPacketStoreIdSize>() == packetStoreID);
		CHECK(report.readUint8() == std::size(ForwardingAndPacketHelper::applications));
		CHECK(report.read<ApplicationProcessId>() == applicationID);
		CHECK(report.readUint8() == std::size(ForwardingAndPacketHelper::services));

		for (uint8_t serviceIndex = 0; serviceIndex < std::size(ForwardingAndPacketHelper::services); serviceIndex++) {
			const auto messages = ForwardingAndPacketHelper::messagesOfService(serviceIndex);
			CHECK(report.read<ServiceTypeNum>() == ForwardingAndPacketHelper::services[serviceIndex]);
			CHECK(report.readUint8() == messages.size());
			for (auto messageType: messages) {
				CHECK(report.read<MessageTypeNum>() == messageType);
			}
		}

		resetPacketSelection();
	}
}

TEST_CASE("Packet selection requests shorter than a packet store ID") {
	auto messageType = GENERATE(StorageAndRetrievalService::MessageType::AddReportTypesToAppProcessConfiguration,
	                            StorageAndRetrievalService::MessageType::DeleteReportTypesFromAppProcessConfiguration,
	                            StorageAndRetrievalService::MessageType::ReportApplicationProcess);

	constexpr uint8_t partialPacketStoreID = 'p';
	Message request(StorageAndRetrievalService::ServiceType, messageType, Message::TC, ApplicationId);
	request.appendUint8(partialPacketStoreID);

	MessageParser::execute(request);

	CHECK(ServiceTests::thrownError(ErrorHandler::AcceptanceErrorType::MessageTooShort));
	CHECK(packetSelection.packetStoreAppProcessConfig.empty());

	resetPacketSelection();
}

TEST_CASE("Deleting a packet store with a request shorter than a packet store ID") {
	constexpr NumOfPacketStores numOfPacketStores = 1;
	Message request(StorageAndRetrievalService::ServiceType,
	                StorageAndRetrievalService::MessageType::DeletePacketStores,
	                Message::TC, ApplicationId);
	request.appendUint16(numOfPacketStores);

	MessageParser::execute(request);

	CHECK(ServiceTests::thrownError(ErrorHandler::AcceptanceErrorType::MessageTooShort));

	resetPacketSelection();
}

TEST_CASE("Deleting a packet store deletes its application process storage-control configuration") {
	auto addReportTypes = [](const String<ECSSPacketStoreIdSize>& packetStoreID) {
		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::AddReportTypesToAppProcessConfiguration,
		                Message::TC, ApplicationId);
		request.appendFixedString(packetStoreID);
		ForwardingAndPacketHelper::validReportTypes(request);
		MessageParser::execute(request);
	};

	auto deletePacketStore = [](const String<ECSSPacketStoreIdSize>& packetStoreID) {
		constexpr NumOfPacketStores numOfPacketStores = 1;
		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::DeletePacketStores,
		                Message::TC, ApplicationId);
		request.appendUint16(numOfPacketStores);
		request.appendFixedString(packetStoreID);
		MessageParser::execute(request);
	};

	auto deleteAllPacketStores = []() {
		constexpr NumOfPacketStores allPacketStores = 0;
		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::DeletePacketStores,
		                Message::TC, ApplicationId);
		request.appendUint16(allPacketStores);
		MessageParser::execute(request);
	};

	auto& configurations = packetSelection.packetStoreAppProcessConfig;

	SECTION("A recreated packet store starts with an empty configuration") {
		auto packetStoreID = addPacketStoreToPacketSelection();
		addReportTypes(packetStoreID);
		REQUIRE(configurations[packetStoreID].definitions.size() == std::size(ForwardingAndPacketHelper::services));

		deletePacketStore(packetStoreID);
		CHECK(not storageAndRetrieval1.packetStoreExists(packetStoreID));
		CHECK(configurations.empty());

		addPacketStoreToPacketSelection();
		CHECK(configurations[packetStoreID].definitions.empty());
		CHECK(ServiceTests::count() == 0);

		resetPacketSelection();
	}

	SECTION("Deleting all packet stores (N = 0)") {
		constexpr uint8_t packetStoreSuffixes[] = {'1', '2'};
		for (auto suffix: packetStoreSuffixes) {
			addReportTypes(addPacketStoreToPacketSelection(suffix));
		}
		REQUIRE(configurations.size() == std::size(packetStoreSuffixes));

		deleteAllPacketStores();

		CHECK(storageAndRetrieval1.currentNumberOfPacketStores() == 0);
		CHECK(configurations.empty());
		CHECK(ServiceTests::count() == 0);

		resetPacketSelection();
	}

	SECTION("Deleting all packet stores (N = 0) keeps a packet store with its storage enabled") {
		constexpr uint8_t deletedPacketStoreSuffixes[] = {'1', '3'};
		constexpr uint8_t keptPacketStoreSuffix = '2';
		constexpr size_t keptPacketStores = 1;
		for (auto suffix: deletedPacketStoreSuffixes) {
			addReportTypes(addPacketStoreToPacketSelection(suffix));
		}
		auto keptPacketStoreID = addPacketStoreToPacketSelection(keptPacketStoreSuffix);
		addReportTypes(keptPacketStoreID);
		storageAndRetrieval1.getPacketStore(keptPacketStoreID).storageStatus = true;
		REQUIRE(configurations.size() == std::size(deletedPacketStoreSuffixes) + keptPacketStores);

		deleteAllPacketStores();

		CHECK(ServiceTests::count() == keptPacketStores);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::ExecutionStartErrorType::DeletionOfPacketStoreWithStorageStatusEnabled) == keptPacketStores);
		CHECK(storageAndRetrieval1.currentNumberOfPacketStores() == keptPacketStores);
		CHECK(storageAndRetrieval1.packetStoreExists(keptPacketStoreID));
		CHECK(configurations.size() == keptPacketStores);
		CHECK(configurations.contains(keptPacketStoreID));

		resetPacketSelection();
	}

	SECTION("Going through more packet stores than can exist at the same time") {
		for (uint16_t store = 0; store <= ECSSMaxPacketStores; store++) {
			auto packetStoreID = addPacketStoreToPacketSelection(static_cast<uint8_t>('a' + store));
			addReportTypes(packetStoreID);
			REQUIRE(configurations[packetStoreID].definitions.size() == std::size(ForwardingAndPacketHelper::services));

			deletePacketStore(packetStoreID);
			REQUIRE(configurations.empty());
		}
		CHECK(ServiceTests::count() == 0);

		resetPacketSelection();
	}
}
