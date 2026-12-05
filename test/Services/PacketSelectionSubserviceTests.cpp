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

		constexpr size_t ConfiguredPacketStores = 1;
		CHECK(ServiceTests::count() == 0);
		REQUIRE(packetSelection.packetStoreAppProcessConfig.size() == ConfiguredPacketStores);
		auto& definitions = packetSelection.packetStoreAppProcessConfig[packetStoreID].definitions;

		for (auto appID: ForwardingAndPacketHelper::applications) {
			for (uint8_t serviceIndex = 0; serviceIndex < std::size(ForwardingAndPacketHelper::services); serviceIndex++) {
				auto appServicePair = std::make_pair(appID, ForwardingAndPacketHelper::services[serviceIndex]);
				const auto Messages = ForwardingAndPacketHelper::messagesOfService(serviceIndex);
				const auto Definition = definitions.find(appServicePair);
				REQUIRE(Definition != definitions.end());
				const auto& reportTypes = Definition->second;
				REQUIRE(reportTypes.size() == Messages.size());

				for (auto messageType: Messages) {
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

		const uint8_t PacketStoreData[ECSSPacketStoreIdSize] = {};
		String<ECSSPacketStoreIdSize> nonExistentPacketStoreID(PacketStoreData);
		request.appendFixedString(nonExistentPacketStoreID);
		ForwardingAndPacketHelper::validReportTypes(request);

		MessageParser::execute(request);

		constexpr uint8_t ExpectedErrors = 1;
		CHECK(ServiceTests::count() == ExpectedErrors);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::NonExistingPacketStore) == ExpectedErrors);
		REQUIRE(packetSelection.packetStoreAppProcessConfig.empty());

		resetPacketSelection();
	}

	SECTION("Requested Application Process is not controlled by the service") {
		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::AddReportTypesToAppProcessConfiguration,
		                Message::TC, ApplicationId);

		constexpr uint8_t NumOfApplications = 1;
		const ApplicationProcessId NotControlledApplicationID = ApplicationId + 1;
		auto packetStoreID = addPacketStoreToPacketSelection();
		request.appendFixedString(packetStoreID);
		request.appendUint8(NumOfApplications);
		request.append<ApplicationProcessId>(NotControlledApplicationID);
		request.appendUint8(ForwardingAndPacketHelper::AllServiceTypes);
		MessageParser::execute(request);

		constexpr uint8_t ExpectedErrors = 1;
		constexpr size_t ConfiguredPacketStores = 1;
		CHECK(ServiceTests::count() == ExpectedErrors);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::ExecutionStartErrorType::NotControlledApplication) == ExpectedErrors);
		REQUIRE(packetSelection.packetStoreAppProcessConfig.size() == ConfiguredPacketStores);

		resetPacketSelection();
	}

	SECTION("The application process that hosts the subservice is controlled without being added") {
		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::AddReportTypesToAppProcessConfiguration,
		                Message::TC, ApplicationId);

		constexpr uint8_t NumOfApplications = 1;
		auto packetStoreID = addPacketStoreToPacketSelection();
		request.appendFixedString(packetStoreID);
		request.appendUint8(NumOfApplications);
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

		auto packetStoreID = addPacketStoreToPacketSelection();
		request.appendFixedString(packetStoreID);
		ForwardingAndPacketHelper::validReportTypes(request);

		auto& definitions = packetSelection.packetStoreAppProcessConfig[packetStoreID].definitions;
		for (auto serviceType: ForwardingAndPacketHelper::allServices) {
			definitions.insert({std::make_pair(ApplicationId, serviceType), {}});
		}
		CHECK(definitions.size() == ECSSMaxServiceTypeDefinitions);

		MessageParser::execute(request);

		CHECK(ServiceTests::count() == 0);
		REQUIRE(definitions.size() == ECSSMaxServiceTypeDefinitions);
		REQUIRE(definitions[std::make_pair(ApplicationId, ForwardingAndPacketHelper::services[0])].size() == std::size(ForwardingAndPacketHelper::messages1));
		REQUIRE(definitions[std::make_pair(ApplicationId, ForwardingAndPacketHelper::services[1])].size() == std::size(ForwardingAndPacketHelper::messages2));

		resetPacketSelection();
	}

	SECTION("Max service types already reached") {
		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::AddReportTypesToAppProcessConfiguration,
		                Message::TC, ApplicationId);

		constexpr uint8_t FreeServiceTypeSlots = 1;

		auto packetStoreID = addPacketStoreToPacketSelection();
		request.appendFixedString(packetStoreID);
		ForwardingAndPacketHelper::validReportTypes(request);

		auto& configuration = packetSelection.packetStoreAppProcessConfig[packetStoreID];
		ForwardingAndPacketHelper::addUnusedServiceTypes(configuration, ApplicationId, ECSSMaxServiceTypeDefinitions - FreeServiceTypeSlots);
		CHECK(configuration.definitions.size() == ECSSMaxServiceTypeDefinitions - FreeServiceTypeSlots);

		MessageParser::execute(request);

		const auto ExpectedErrors = std::size(ForwardingAndPacketHelper::messages2);
		CHECK(ServiceTests::count() == ExpectedErrors);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::ExecutionStartErrorType::MaxServiceTypesReached) == ExpectedErrors);
		REQUIRE(configuration.definitions.size() == ECSSMaxServiceTypeDefinitions);

		resetPacketSelection();
	}

	SECTION("Report type of an already added service type, after the max service types are reached") {
		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::AddReportTypesToAppProcessConfiguration,
		                Message::TC, ApplicationId);

		constexpr uint8_t FreeServiceTypeSlots = 1;
		constexpr uint8_t NumOfApplications = 1;
		constexpr uint8_t NumOfServices = 2;
		constexpr uint8_t NumOfMessages = 1;
		const ServiceTypeNum NewServiceType = ForwardingAndPacketHelper::services[0];
		const ServiceTypeNum ExistingServiceType = ForwardingAndPacketHelper::services[1];

		auto packetStoreID = addPacketStoreToPacketSelection();

		auto& configuration = packetSelection.packetStoreAppProcessConfig[packetStoreID];
		configuration.definitions[std::make_pair(ApplicationId, ExistingServiceType)].push_back(ForwardingAndPacketHelper::messages2[0]);
		ForwardingAndPacketHelper::addUnusedServiceTypes(configuration, ApplicationId, ECSSMaxServiceTypeDefinitions - FreeServiceTypeSlots);
		REQUIRE(configuration.definitions.size() == ECSSMaxServiceTypeDefinitions - FreeServiceTypeSlots);

		request.appendFixedString(packetStoreID);
		request.appendUint8(NumOfApplications);
		request.append<ApplicationProcessId>(ApplicationId);
		request.appendUint8(NumOfServices);
		request.append<ServiceTypeNum>(NewServiceType); // reaches the maximum
		request.appendUint8(NumOfMessages);
		request.append<MessageTypeNum>(ForwardingAndPacketHelper::messages1[0]);
		request.append<ServiceTypeNum>(ExistingServiceType);
		request.appendUint8(NumOfMessages);
		request.append<MessageTypeNum>(ForwardingAndPacketHelper::messages2[1]);

		MessageParser::execute(request);

		CHECK(ServiceTests::count() == 0);
		CHECK(configuration.isReportTypeAdded(ApplicationId, NewServiceType, ForwardingAndPacketHelper::messages1[0]));
		CHECK(configuration.isReportTypeAdded(ApplicationId, ExistingServiceType, ForwardingAndPacketHelper::messages2[1]));

		resetPacketSelection();
	}

	SECTION("All report types already allowed") {
		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::AddReportTypesToAppProcessConfiguration,
		                Message::TC, ApplicationId);

		const ServiceTypeNum ServiceType = ForwardingAndPacketHelper::services[0];
		auto packetStoreID = addPacketStoreToPacketSelection();
		request.appendFixedString(packetStoreID);
		ForwardingAndPacketHelper::validReportTypes(request);

		auto& definitions = packetSelection.packetStoreAppProcessConfig[packetStoreID].definitions;
		for (auto message: AllReportTypes::findReportTypes(ServiceType)) {
			definitions[std::make_pair(ApplicationId, ServiceType)].push_back(message);
		}

		MessageParser::execute(request);

		const auto ExpectedErrors = std::size(ForwardingAndPacketHelper::messages1);
		CHECK(ServiceTests::count() == ExpectedErrors);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::ExecutionStartErrorType::MaxReportTypesReached) == ExpectedErrors);
		REQUIRE(definitions[std::make_pair(ApplicationId, ServiceType)].size() == AllReportTypes::findReportTypes(ServiceType).size());

		resetPacketSelection();
	}

	SECTION("Max report types already reached") {
		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::AddReportTypesToAppProcessConfiguration,
		                Message::TC, ApplicationId);

		constexpr uint8_t FreeReportTypeSlots = 1;
		const ServiceTypeNum ServiceType1 = ForwardingAndPacketHelper::services[0];
		const ServiceTypeNum ServiceType2 = ForwardingAndPacketHelper::services[1];

		auto packetStoreID = addPacketStoreToPacketSelection();
		request.appendFixedString(packetStoreID);
		ForwardingAndPacketHelper::validReportTypes(request);

		auto& definitions = packetSelection.packetStoreAppProcessConfig[packetStoreID].definitions;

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
		CHECK(ServiceTests::count() == ExpectedErrors);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::ExecutionStartErrorType::MaxReportTypesReached) == ExpectedErrors);
		REQUIRE(definitions.size() == std::size(ForwardingAndPacketHelper::services));
		REQUIRE(definitions[appServicePair1].size() == NumOfMessages1);
		REQUIRE(definitions[appServicePair2].size() == NumOfMessages2);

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

		constexpr size_t ReportTypesPerService = 1;
		CHECK(ServiceTests::count() == 0);
		auto& definitions = packetSelection.packetStoreAppProcessConfig[packetStoreID].definitions;
		REQUIRE(definitions.size() == std::size(ForwardingAndPacketHelper::services));

		for (auto appID: ForwardingAndPacketHelper::applications) {
			for (auto& serviceType: ForwardingAndPacketHelper::services) {
				auto appServicePair = std::make_pair(appID, serviceType);
				const auto Definition = definitions.find(appServicePair);
				REQUIRE(Definition != definitions.end());
				const auto& reportTypes = Definition->second;
				REQUIRE(reportTypes.size() == ReportTypesPerService);
				REQUIRE(std::find(reportTypes.begin(), reportTypes.end(), ForwardingAndPacketHelper::messages1[0]) != reportTypes.end());
			}
		}

		resetPacketSelection();
	}

	SECTION("Valid and invalid application-related requests combined") {
		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::AddReportTypesToAppProcessConfiguration,
		                Message::TC, ApplicationId);

		const ApplicationProcessId ApplicationID1 = ForwardingAndPacketHelper::validInvalidApplications[0];
		const ApplicationProcessId ApplicationID3 = ForwardingAndPacketHelper::validInvalidApplications[2];
		constexpr uint8_t FreeServiceTypeSlots = 1;
		constexpr uint8_t NotControlledApplications = 1;

		auto packetStoreID = addPacketStoreToPacketSelection();
		packetSelection.controlledApplications.push_back(ApplicationID3);
		request.appendFixedString(packetStoreID);
		ForwardingAndPacketHelper::validInvalidReportTypes(request);

		auto& configuration = packetSelection.packetStoreAppProcessConfig[packetStoreID];
		ForwardingAndPacketHelper::addUnusedServiceTypes(configuration, ApplicationID3, ECSSMaxServiceTypeDefinitions - FreeServiceTypeSlots);
		CHECK(configuration.definitions.size() == ECSSMaxServiceTypeDefinitions - FreeServiceTypeSlots);

		MessageParser::execute(request);

		constexpr auto NotControlledReportTypes = ForwardingAndPacketHelper::ReportTypesOfServices;
		const auto ReportTypesWithoutServiceTypeSlot = std::size(ForwardingAndPacketHelper::messages2);
		const uint8_t ServicesWithOneReportType = ForwardingAndPacketHelper::countServicesWithOneReportType();
		CHECK(ServiceTests::count() == NotControlledReportTypes + ReportTypesWithoutServiceTypeSlot + ServicesWithOneReportType);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::ExecutionStartErrorType::NotControlledApplication) == NotControlledReportTypes);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::ExecutionStartErrorType::MaxServiceTypesReached) == ReportTypesWithoutServiceTypeSlot);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::ExecutionStartErrorType::MaxReportTypesReached) == ServicesWithOneReportType);

		const auto ControlledApplications = std::size(ForwardingAndPacketHelper::validInvalidApplications) - NotControlledApplications;
		auto& definitions = configuration.definitions;
		REQUIRE(definitions.size() == ControlledApplications * ECSSMaxServiceTypeDefinitions);
		for (auto serviceType: ForwardingAndPacketHelper::allServices) {
			REQUIRE(definitions.find(std::make_pair(ApplicationID1, serviceType)) != definitions.end());
		}

		resetPacketSelection();
	}

	SECTION("Valid addition of all report types of a specified service type") {
		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::AddReportTypesToAppProcessConfiguration,
		                Message::TC, ApplicationId);

		auto packetStoreID = addPacketStoreToPacketSelection();
		request.appendFixedString(packetStoreID);
		ForwardingAndPacketHelper::validAllReportsOfService(request);

		MessageParser::execute(request);

		CHECK(ServiceTests::count() == 0);
		auto& definitions = packetSelection.packetStoreAppProcessConfig[packetStoreID].definitions;
		for (auto serviceType: ForwardingAndPacketHelper::services) {
			REQUIRE(definitions[std::make_pair(ApplicationId, serviceType)].size() ==
			        AllReportTypes::findReportTypes(serviceType).size());
		}

		resetPacketSelection();
	}

	SECTION("Addition of all report types of a service type, combined with invalid requests") {
		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::AddReportTypesToAppProcessConfiguration,
		                Message::TC, ApplicationId);

		const ApplicationProcessId ApplicationID1 = ForwardingAndPacketHelper::validInvalidApplications[0];
		const ApplicationProcessId ApplicationID2 = ForwardingAndPacketHelper::validInvalidApplications[1];

		auto packetStoreID = addPacketStoreToPacketSelection();
		packetSelection.controlledApplications.push_back(ApplicationID2);
		request.appendFixedString(packetStoreID);
		ForwardingAndPacketHelper::validInvalidAllReportsOfService(request);

		MessageParser::execute(request);

		constexpr auto NotControlledReportTypes = ForwardingAndPacketHelper::ReportTypesOfServices;
		CHECK(ServiceTests::count() == NotControlledReportTypes);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::ExecutionStartErrorType::NotControlledApplication) == NotControlledReportTypes);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::ExecutionStartErrorType::MaxServiceTypesReached) == 0);

		auto& configuration = packetSelection.packetStoreAppProcessConfig[packetStoreID];
		auto& definitions = configuration.definitions;
		REQUIRE(definitions.size() == ECSSMaxServiceTypeDefinitions + std::size(ForwardingAndPacketHelper::services));

		REQUIRE(configuration.countServicesOfApplication(ApplicationID1) == ECSSMaxServiceTypeDefinitions);
		REQUIRE(configuration.countServicesOfApplication(ApplicationID2) == std::size(ForwardingAndPacketHelper::services));

		for (auto& serviceType: ForwardingAndPacketHelper::allServices) {
			REQUIRE(definitions[std::make_pair(ApplicationID1, serviceType)].size() ==
			        AllReportTypes::findReportTypes(serviceType).size());
		}
		for (auto& serviceType: ForwardingAndPacketHelper::services) {
			REQUIRE(definitions[std::make_pair(ApplicationID2, serviceType)].size() ==
			        AllReportTypes::findReportTypes(serviceType).size());
		}

		resetPacketSelection();
	}

	SECTION("Valid addition of all report types of an application process") {
		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::AddReportTypesToAppProcessConfiguration,
		                Message::TC, ApplicationId);

		auto packetStoreID = addPacketStoreToPacketSelection();
		request.appendFixedString(packetStoreID);
		ForwardingAndPacketHelper::validAllReportsOfApp(request);

		MessageParser::execute(request);

		CHECK(ServiceTests::count() == 0);
		auto& definitions = packetSelection.packetStoreAppProcessConfig[packetStoreID].definitions;
		REQUIRE(definitions.size() == ECSSMaxServiceTypeDefinitions);

		for (auto serviceType: ForwardingAndPacketHelper::allServices) {
			REQUIRE(std::equal(definitions[std::make_pair(ApplicationId, serviceType)].begin(),
			                   definitions[std::make_pair(ApplicationId, serviceType)].end(),
			                   AllReportTypes::findReportTypes(serviceType).begin()));
		}

		resetPacketSelection();
	}

	SECTION("Addition of all report types of an application process, combined with invalid request") {
		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::AddReportTypesToAppProcessConfiguration,
		                Message::TC, ApplicationId);

		const ApplicationProcessId ApplicationID2 = ForwardingAndPacketHelper::validInvalidApplications[1];

		auto packetStoreID = addPacketStoreToPacketSelection();
		packetSelection.controlledApplications.push_back(ApplicationID2);
		request.appendFixedString(packetStoreID);
		ForwardingAndPacketHelper::validInvalidAllReportsOfApp(request);

		MessageParser::execute(request);

		constexpr uint8_t NotControlledApplications = 1;
		constexpr auto NotControlledReportTypes = ForwardingAndPacketHelper::ReportTypesOfServices;
		CHECK(ServiceTests::count() == NotControlledReportTypes);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::ExecutionStartErrorType::NotControlledApplication) == NotControlledReportTypes);
		auto& definitions = packetSelection.packetStoreAppProcessConfig[packetStoreID].definitions;

		const auto ControlledApplications = std::size(ForwardingAndPacketHelper::validInvalidApplications) - NotControlledApplications;
		REQUIRE(definitions.size() == ControlledApplications * ECSSMaxServiceTypeDefinitions);

		resetPacketSelection();
	}

	SECTION("Requesting all report types of a service type again") {
		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::AddReportTypesToAppProcessConfiguration,
		                Message::TC, ApplicationId);

		auto packetStoreID = addPacketStoreToPacketSelection();
		request.appendFixedString(packetStoreID);
		ForwardingAndPacketHelper::validAllReportsOfService(request);

		MessageParser::execute(request);
		request.resetRead();
		MessageParser::execute(request);

		CHECK(ServiceTests::count() == 0);
		auto& definitions = packetSelection.packetStoreAppProcessConfig[packetStoreID].definitions;
		for (auto serviceType: ForwardingAndPacketHelper::services) {
			REQUIRE(definitions[std::make_pair(ApplicationId, serviceType)].size() ==
			        AllReportTypes::findReportTypes(serviceType).size());
		}

		resetPacketSelection();
	}

	SECTION("Requesting all report types of a service type replaces its definition") {
		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::AddReportTypesToAppProcessConfiguration,
		                Message::TC, ApplicationId);

		constexpr MessageTypeNum MeaninglessMessageType = ForwardingAndPacketHelper::FirstUnusedMessageType;
		constexpr uint8_t NumOfApplications = 1;
		constexpr uint8_t NumOfServices = 1;
		const ServiceTypeNum ServiceType = ForwardingAndPacketHelper::services[0];

		auto packetStoreID = addPacketStoreToPacketSelection();
		auto& configuration = packetSelection.packetStoreAppProcessConfig[packetStoreID];
		configuration.definitions[std::make_pair(ApplicationId, ServiceType)].push_back(MeaninglessMessageType);

		request.appendFixedString(packetStoreID);
		request.appendUint8(NumOfApplications);
		request.append<ApplicationProcessId>(ApplicationId);
		request.appendUint8(NumOfServices);
		request.append<ServiceTypeNum>(ServiceType);
		request.appendUint8(ForwardingAndPacketHelper::AllMessageTypes);

		MessageParser::execute(request);

		CHECK(ServiceTests::count() == 0);
		CHECK(not configuration.isReportTypeAdded(ApplicationId, ServiceType, MeaninglessMessageType));
		REQUIRE(configuration.countReportsOfService(ApplicationId, ServiceType) ==
		        AllReportTypes::findReportTypes(ServiceType).size());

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

		constexpr ServiceTypeNum NonExistentServiceType = ForwardingAndPacketHelper::FirstUnusedServiceType;
		constexpr uint8_t NumOfApplications = 1;
		const ServiceTypeNum ValidServiceType = ForwardingAndPacketHelper::services[0];
		const ServiceTypeNum RequestedServiceTypes[] = {NonExistentServiceType, ValidServiceType};

		auto packetStoreID = addPacketStoreToPacketSelection();
		request.appendFixedString(packetStoreID);

		request.appendUint8(NumOfApplications);
		request.append<ApplicationProcessId>(ApplicationId);
		request.appendUint8(std::size(RequestedServiceTypes));
		for (auto serviceType: RequestedServiceTypes) {
			request.append<ServiceTypeNum>(serviceType);
			request.appendUint8(std::size(ForwardingAndPacketHelper::messages1));
			for (auto messageType: ForwardingAndPacketHelper::messages1) {
				request.append<MessageTypeNum>(messageType);
			}
		}

		MessageParser::execute(request);

		constexpr uint8_t RejectedServiceTypes = 1;
		const auto ExpectedErrors = std::size(ForwardingAndPacketHelper::messages1);
		CHECK(ServiceTests::count() == ExpectedErrors);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::ExecutionStartErrorType::NonExistentServiceTypeDefinition) == ExpectedErrors);

		auto& definitions = packetSelection.packetStoreAppProcessConfig[packetStoreID].definitions;
		REQUIRE(definitions.size() == std::size(RequestedServiceTypes) - RejectedServiceTypes);
		REQUIRE(definitions.find(std::make_pair(ApplicationId, NonExistentServiceType)) == definitions.end());
		REQUIRE(definitions[std::make_pair(ApplicationId, ValidServiceType)].size() == std::size(ForwardingAndPacketHelper::messages1));

		resetPacketSelection();
	}

	SECTION("Requested service type that does not exist, asking for all message types to be added (N3 = 0)") {
		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::AddReportTypesToAppProcessConfiguration,
		                Message::TC, ApplicationId);

		constexpr ServiceTypeNum NonExistentServiceType = ForwardingAndPacketHelper::FirstUnusedServiceType;
		constexpr uint8_t NumOfApplications = 1;
		constexpr uint8_t NumOfServices = 1;

		auto packetStoreID = addPacketStoreToPacketSelection();
		request.appendFixedString(packetStoreID);

		request.appendUint8(NumOfApplications);
		request.append<ApplicationProcessId>(ApplicationId);
		request.appendUint8(NumOfServices);
		request.append<ServiceTypeNum>(NonExistentServiceType);
		request.appendUint8(ForwardingAndPacketHelper::AllMessageTypes);

		MessageParser::execute(request);

		constexpr uint8_t ExpectedErrors = 1;
		CHECK(ServiceTests::count() == ExpectedErrors);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::ExecutionStartErrorType::NonExistentServiceTypeDefinition) == ExpectedErrors);
		REQUIRE(packetSelection.packetStoreAppProcessConfig[packetStoreID].definitions.empty());

		resetPacketSelection();
	}
}

TEST_CASE("Delete report types from the packet selection subservice") {
	auto populatePacketSelection = [](const String<ECSSPacketStoreIdSize>& packetStoreID, ApplicationProcessId applicationID) {
		auto& definitions = packetSelection.packetStoreAppProcessConfig[packetStoreID].definitions;
		for (uint8_t serviceIndex = 0; serviceIndex < std::size(ForwardingAndPacketHelper::services); serviceIndex++) {
			ServiceTypeNum serviceType = ForwardingAndPacketHelper::services[serviceIndex];
			const auto Messages = ForwardingAndPacketHelper::messagesOfService(serviceIndex);
			for (auto messageType: Messages) {
				definitions[std::make_pair(applicationID, serviceType)].push_back(messageType);
			}
		}
	};

	SECTION("Requested packet store, not present in the storage and retrieval subservice") {
		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::DeleteReportTypesFromAppProcessConfiguration,
		                Message::TC, ApplicationId);

		const uint8_t PacketStoreData[ECSSPacketStoreIdSize] = {};
		String<ECSSPacketStoreIdSize> nonExistentPacketStoreID(PacketStoreData);
		request.appendFixedString(nonExistentPacketStoreID);
		request.appendUint8(ForwardingAndPacketHelper::AllApplicationProcesses);

		MessageParser::execute(request);

		constexpr uint8_t ExpectedErrors = 1;
		CHECK(ServiceTests::count() == ExpectedErrors);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::ExecutionStartErrorType::NonExistingPacketStore) == ExpectedErrors);

		resetPacketSelection();
	}

	SECTION("Empty the application process storage-control configuration (N1 = 0)") {
		auto packetStoreID = addPacketStoreToPacketSelection();
		populatePacketSelection(packetStoreID, ApplicationId);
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
		constexpr uint8_t NumOfApplications = 1;
		constexpr uint8_t NumOfServices = 1;
		constexpr uint8_t NumOfMessages = 1;
		auto packetStoreID = addPacketStoreToPacketSelection();
		populatePacketSelection(packetStoreID, ApplicationId);
		auto& definitions = packetSelection.packetStoreAppProcessConfig[packetStoreID].definitions;
		const ServiceTypeNum ServiceType = ForwardingAndPacketHelper::services[0];
		auto appServicePair = std::make_pair(ApplicationId, ServiceType);
		REQUIRE(definitions[appServicePair].size() == std::size(ForwardingAndPacketHelper::messages1));

		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::DeleteReportTypesFromAppProcessConfiguration,
		                Message::TC, ApplicationId);
		request.appendFixedString(packetStoreID);
		request.appendUint8(NumOfApplications);
		request.append<ApplicationProcessId>(ApplicationId);
		request.appendUint8(NumOfServices);
		request.append<ServiceTypeNum>(ServiceType);
		request.appendUint8(NumOfMessages);
		request.append<MessageTypeNum>(ForwardingAndPacketHelper::messages1[0]);

		MessageParser::execute(request);

		CHECK(ServiceTests::count() == 0);
		const auto Definition = definitions.find(appServicePair);
		REQUIRE(Definition != definitions.end());
		const auto& reportTypes = Definition->second;
		REQUIRE(reportTypes.size() == std::size(ForwardingAndPacketHelper::messages1) - NumOfMessages);
		REQUIRE(std::find(reportTypes.begin(), reportTypes.end(), ForwardingAndPacketHelper::messages1[1]) != reportTypes.end());

		Message secondRequest(StorageAndRetrievalService::ServiceType,
		                      StorageAndRetrievalService::MessageType::DeleteReportTypesFromAppProcessConfiguration,
		                      Message::TC, ApplicationId);
		secondRequest.appendFixedString(packetStoreID);
		secondRequest.appendUint8(NumOfApplications);
		secondRequest.append<ApplicationProcessId>(ApplicationId);
		secondRequest.appendUint8(NumOfServices);
		secondRequest.append<ServiceTypeNum>(ServiceType);
		secondRequest.appendUint8(NumOfMessages);
		secondRequest.append<MessageTypeNum>(ForwardingAndPacketHelper::messages1[1]);

		MessageParser::execute(secondRequest);

		CHECK(ServiceTests::count() == 0);
		REQUIRE(definitions.find(appServicePair) == definitions.end());
		REQUIRE(definitions.size() == std::size(ForwardingAndPacketHelper::services) - NumOfServices);

		resetPacketSelection();
	}

	SECTION("Delete a whole service type definition (N3 = 0)") {
		constexpr uint8_t NumOfApplications = 1;
		constexpr uint8_t NumOfServices = 1;
		auto packetStoreID = addPacketStoreToPacketSelection();
		populatePacketSelection(packetStoreID, ApplicationId);
		auto& definitions = packetSelection.packetStoreAppProcessConfig[packetStoreID].definitions;
		const ServiceTypeNum ServiceType = ForwardingAndPacketHelper::services[0];

		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::DeleteReportTypesFromAppProcessConfiguration,
		                Message::TC, ApplicationId);
		request.appendFixedString(packetStoreID);
		request.appendUint8(NumOfApplications);
		request.append<ApplicationProcessId>(ApplicationId);
		request.appendUint8(NumOfServices);
		request.append<ServiceTypeNum>(ServiceType);
		request.appendUint8(ForwardingAndPacketHelper::AllMessageTypes);

		MessageParser::execute(request);

		CHECK(ServiceTests::count() == 0);
		REQUIRE(definitions.find(std::make_pair(ApplicationId, ServiceType)) == definitions.end());
		REQUIRE(definitions.size() == std::size(ForwardingAndPacketHelper::services) - NumOfServices);

		resetPacketSelection();
	}

	SECTION("Delete a whole application process definition (N2 = 0)") {
		constexpr ApplicationProcessId OtherApplicationID = ApplicationId + 1;
		constexpr uint8_t NumOfApplications = 1;
		constexpr ServiceTypeNum ExtraServiceTypes[] = {std::numeric_limits<ServiceTypeNum>::min(),
		                                                std::numeric_limits<ServiceTypeNum>::max()};
		auto packetStoreID = addPacketStoreToPacketSelection();
		populatePacketSelection(packetStoreID, ApplicationId);
		populatePacketSelection(packetStoreID, OtherApplicationID);
		auto& configuration = packetSelection.packetStoreAppProcessConfig[packetStoreID];
		auto& definitions = configuration.definitions;
		for (auto serviceType: ExtraServiceTypes) {
			definitions.insert({std::make_pair(ApplicationId, serviceType), {}});
		}
		const auto OtherApplicationDefinitions = std::size(ForwardingAndPacketHelper::services);
		REQUIRE(definitions.size() ==
		        std::size(ForwardingAndPacketHelper::services) + std::size(ExtraServiceTypes) + OtherApplicationDefinitions);

		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::DeleteReportTypesFromAppProcessConfiguration,
		                Message::TC, ApplicationId);
		request.appendFixedString(packetStoreID);
		request.appendUint8(NumOfApplications);
		request.append<ApplicationProcessId>(ApplicationId);
		request.appendUint8(ForwardingAndPacketHelper::AllServiceTypes);

		MessageParser::execute(request);

		CHECK(ServiceTests::count() == 0);
		CHECK(not configuration.isApplicationEnabled(ApplicationId));
		CHECK(configuration.isApplicationEnabled(OtherApplicationID));
		REQUIRE(definitions.size() == OtherApplicationDefinitions);

		resetPacketSelection();
	}

	SECTION("Deleting an application process without definitions, next to one that has them") {
		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::DeleteReportTypesFromAppProcessConfiguration,
		                Message::TC, ApplicationId);
		constexpr ApplicationProcessId ConfiguredApplicationID = ApplicationId + 1;
		const ServiceTypeNum ServiceType = ForwardingAndPacketHelper::services[0];
		ApplicationProcessConfiguration configuration;
		configuration.definitions.insert({std::make_pair(ConfiguredApplicationID, ServiceType), {}});

		configuration.deleteApplicationProcess(request, ApplicationId);

		constexpr uint8_t ExpectedErrors = 1;
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::ExecutionStartErrorType::NonExistentApplicationProcess) == ExpectedErrors);
		REQUIRE(configuration.isServiceAdded(ConfiguredApplicationID, ServiceType));
		REQUIRE(configuration.countServicesOfApplication(ApplicationId) == 0);

		resetPacketSelection();
	}

	SECTION("Requested deletions of non-existent definitions") {
		constexpr ApplicationProcessId NonExistentApplicationID = ApplicationId + 1;
		constexpr ServiceTypeNum UnconfiguredServiceType = ParameterStatisticsService::ServiceType;
		constexpr MessageTypeNum NonExistentMessageType = ForwardingAndPacketHelper::FirstUnusedMessageType;
		constexpr uint8_t NumOfApplications = 2;
		constexpr uint8_t NumOfServicesOfNonExistentApplication = 1;
		constexpr uint8_t NumOfServices = 2;
		constexpr uint8_t NumOfMessages = 1;

		auto packetStoreID = addPacketStoreToPacketSelection();
		populatePacketSelection(packetStoreID, ApplicationId);
		auto& definitions = packetSelection.packetStoreAppProcessConfig[packetStoreID].definitions;
		const ServiceTypeNum ServiceType = ForwardingAndPacketHelper::services[0];

		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::DeleteReportTypesFromAppProcessConfiguration,
		                Message::TC, ApplicationId);
		request.appendFixedString(packetStoreID);
		request.appendUint8(NumOfApplications);
		request.append<ApplicationProcessId>(NonExistentApplicationID);
		request.appendUint8(NumOfServicesOfNonExistentApplication);
		request.append<ServiceTypeNum>(ServiceType);
		request.appendUint8(std::size(ForwardingAndPacketHelper::messages1));
		for (auto messageType: ForwardingAndPacketHelper::messages1) {
			request.append<MessageTypeNum>(messageType);
		}
		request.append<ApplicationProcessId>(ApplicationId);
		request.appendUint8(NumOfServices);
		request.append<ServiceTypeNum>(UnconfiguredServiceType);
		request.appendUint8(ForwardingAndPacketHelper::AllMessageTypes);
		request.append<ServiceTypeNum>(ServiceType);
		request.appendUint8(NumOfMessages);
		request.append<MessageTypeNum>(NonExistentMessageType);

		MessageParser::execute(request);

		const auto NonExistentApplicationErrors = std::size(ForwardingAndPacketHelper::messages1);
		constexpr uint8_t NonExistentServiceTypeErrors = 1;
		constexpr uint8_t NonExistentReportTypeErrors = NumOfMessages;
		CHECK(ServiceTests::count() == NonExistentApplicationErrors + NonExistentServiceTypeErrors + NonExistentReportTypeErrors);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::ExecutionStartErrorType::NonExistentApplicationProcess) == NonExistentApplicationErrors);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::ExecutionStartErrorType::NonExistentServiceTypeDefinition) == NonExistentServiceTypeErrors);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::ExecutionStartErrorType::NonExistentReportTypeDefinition) == NonExistentReportTypeErrors);
		REQUIRE(definitions.size() == std::size(ForwardingAndPacketHelper::services));
		REQUIRE(definitions[std::make_pair(ApplicationId, ServiceType)].size() == std::size(ForwardingAndPacketHelper::messages1));

		resetPacketSelection();
	}

	SECTION("Deleting the last report type of a service type twice in one request") {
		constexpr uint8_t NumOfApplications = 1;
		constexpr uint8_t NumOfServices = 1;
		constexpr uint8_t CopiesOfReportType = 2;
		const ServiceTypeNum ServiceType = ForwardingAndPacketHelper::services[0];
		const MessageTypeNum MessageType = ForwardingAndPacketHelper::messages1[0];
		const ServiceTypeNum UnaffectedServiceType = ForwardingAndPacketHelper::services[1];
		const MessageTypeNum UnaffectedMessageType = ForwardingAndPacketHelper::messages2[0];

		auto packetStoreID = addPacketStoreToPacketSelection();
		auto& definitions = packetSelection.packetStoreAppProcessConfig[packetStoreID].definitions;
		definitions[std::make_pair(ApplicationId, ServiceType)].push_back(MessageType);
		definitions[std::make_pair(ApplicationId, UnaffectedServiceType)].push_back(UnaffectedMessageType);

		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::DeleteReportTypesFromAppProcessConfiguration,
		                Message::TC, ApplicationId);
		request.appendFixedString(packetStoreID);
		request.appendUint8(NumOfApplications);
		request.append<ApplicationProcessId>(ApplicationId);
		request.appendUint8(NumOfServices);
		request.append<ServiceTypeNum>(ServiceType);
		request.appendUint8(CopiesOfReportType);
		for (uint8_t copy = 0; copy < CopiesOfReportType; copy++) {
			request.append<MessageTypeNum>(MessageType);
		}

		MessageParser::execute(request);

		constexpr uint8_t ExpectedErrors = 1;
		constexpr size_t UnaffectedDefinitions = 1;
		constexpr size_t UnaffectedReportTypes = 1;
		CHECK(ServiceTests::count() == ExpectedErrors);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::ExecutionStartErrorType::NonExistentReportTypeDefinition) == ExpectedErrors);
		REQUIRE(definitions.size() == UnaffectedDefinitions);
		const auto UnaffectedDefinition = definitions.find(std::make_pair(ApplicationId, UnaffectedServiceType));
		REQUIRE(UnaffectedDefinition != definitions.end());
		REQUIRE(UnaffectedDefinition->second.size() == UnaffectedReportTypes);
		CHECK(UnaffectedDefinition->second.front() == UnaffectedMessageType);

		resetPacketSelection();
	}
}

TEST_CASE("Report the content of the application process storage-control configuration") {
	SECTION("Requested packet store, not present in the storage and retrieval subservice") {
		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::ReportApplicationProcess,
		                Message::TC, ApplicationId);

		const uint8_t PacketStoreData[ECSSPacketStoreIdSize] = {};
		String<ECSSPacketStoreIdSize> nonExistentPacketStoreID(PacketStoreData);
		request.appendFixedString(nonExistentPacketStoreID);

		MessageParser::execute(request);

		constexpr uint8_t ExpectedErrors = 1;
		CHECK(ServiceTests::count() == ExpectedErrors);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::ExecutionStartErrorType::NonExistingPacketStore) == ExpectedErrors);

		resetPacketSelection();
	}

	SECTION("Valid content report of the application process storage-control configuration") {
		Message addRequest(StorageAndRetrievalService::ServiceType,
		                   StorageAndRetrievalService::MessageType::AddReportTypesToAppProcessConfiguration,
		                   Message::TC, ApplicationId);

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

		constexpr uint8_t ExpectedReports = 1;
		CHECK(ServiceTests::count() == ExpectedReports);
		Message report = ServiceTests::get(0);
		REQUIRE(report.serviceType == StorageAndRetrievalService::ServiceType);
		REQUIRE(report.messageType == StorageAndRetrievalService::MessageType::ApplicationProcessReport);

		CHECK(report.readFixedString<ECSSPacketStoreIdSize>() == packetStoreID);
		CHECK(report.readUint8() == std::size(ForwardingAndPacketHelper::applications));
		CHECK(report.read<ApplicationProcessId>() == ApplicationId);
		CHECK(report.readUint8() == std::size(ForwardingAndPacketHelper::services));

		for (uint8_t serviceIndex = 0; serviceIndex < std::size(ForwardingAndPacketHelper::services); serviceIndex++) {
			const auto Messages = ForwardingAndPacketHelper::messagesOfService(serviceIndex);
			CHECK(report.read<ServiceTypeNum>() == ForwardingAndPacketHelper::services[serviceIndex]);
			CHECK(report.readUint8() == Messages.size());
			for (auto messageType: Messages) {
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

	constexpr uint8_t PartialPacketStoreID = 'p';
	Message request(StorageAndRetrievalService::ServiceType, messageType, Message::TC, ApplicationId);
	request.appendUint8(PartialPacketStoreID);

	MessageParser::execute(request);

	CHECK(ServiceTests::thrownError(ErrorHandler::AcceptanceErrorType::MessageTooShort));
	CHECK(packetSelection.packetStoreAppProcessConfig.empty());

	resetPacketSelection();
}

TEST_CASE("Deleting a packet store with a request shorter than a packet store ID") {
	constexpr NumOfPacketStores SinglePacketStore = 1;
	Message request(StorageAndRetrievalService::ServiceType,
	                StorageAndRetrievalService::MessageType::DeletePacketStores,
	                Message::TC, ApplicationId);
	request.appendUint16(SinglePacketStore);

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
		constexpr NumOfPacketStores SinglePacketStore = 1;
		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::DeletePacketStores,
		                Message::TC, ApplicationId);
		request.appendUint16(SinglePacketStore);
		request.appendFixedString(packetStoreID);
		MessageParser::execute(request);
	};

	auto deleteAllPacketStores = []() {
		constexpr NumOfPacketStores AllPacketStores = 0;
		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::DeletePacketStores,
		                Message::TC, ApplicationId);
		request.appendUint16(AllPacketStores);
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
		constexpr uint8_t PacketStoreSuffixes[] = {'1', '2'};
		for (auto suffix: PacketStoreSuffixes) {
			addReportTypes(addPacketStoreToPacketSelection(suffix));
		}
		REQUIRE(configurations.size() == std::size(PacketStoreSuffixes));

		deleteAllPacketStores();

		CHECK(storageAndRetrieval1.currentNumberOfPacketStores() == 0);
		CHECK(configurations.empty());
		CHECK(ServiceTests::count() == 0);

		resetPacketSelection();
	}

	SECTION("Deleting all packet stores (N = 0) keeps a packet store with its storage enabled") {
		constexpr uint8_t DeletedPacketStoreSuffixes[] = {'1', '3'};
		constexpr uint8_t KeptPacketStoreSuffix = '2';
		constexpr size_t KeptPacketStores = 1;
		for (auto suffix: DeletedPacketStoreSuffixes) {
			addReportTypes(addPacketStoreToPacketSelection(suffix));
		}
		auto keptPacketStoreID = addPacketStoreToPacketSelection(KeptPacketStoreSuffix);
		addReportTypes(keptPacketStoreID);
		storageAndRetrieval1.getPacketStore(keptPacketStoreID).storageStatus = true;
		REQUIRE(configurations.size() == std::size(DeletedPacketStoreSuffixes) + KeptPacketStores);

		deleteAllPacketStores();

		CHECK(ServiceTests::count() == KeptPacketStores);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::ExecutionStartErrorType::DeletionOfPacketStoreWithStorageStatusEnabled) == KeptPacketStores);
		CHECK(storageAndRetrieval1.currentNumberOfPacketStores() == KeptPacketStores);
		CHECK(storageAndRetrieval1.packetStoreExists(keptPacketStoreID));
		CHECK(configurations.size() == KeptPacketStores);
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
