#include "Services/PacketSelectionSubservice.hpp"
#include "Services/StorageAndRetrievalService.hpp"

void PacketSelectionSubservice::addReportTypesToAppProcessConfiguration(Message& request) {
	if (!request.assertTC(StorageAndRetrievalService::ServiceType,
	StorageAndRetrievalService::MessageType::AddReportTypesToAppProcessConfiguration)) {
		return;
	}

	const auto RequestedPacketStoreID = request.readFixedString<ECSSPacketStoreIdSize>();
	if (not mainService.packetStoreExists(RequestedPacketStoreID)) {
		ErrorHandler::reportError(request, ErrorHandler::ExecutionStartErrorType::NonExistingPacketStore);
		return;
	}
	auto& configuration = packetStoreAppProcessConfig[RequestedPacketStoreID];

	const uint8_t NumOfApplications = request.readUint8();

	for (uint8_t app = 0; app < NumOfApplications; app++) {
		const ApplicationProcessId RequestedApplicationID = request.read<ApplicationProcessId>();
		const uint8_t NumOfServices = request.readUint8();

		if (not configuration.checkApplicationOfAppProcessConfigValid(request, RequestedApplicationID, NumOfServices,
		controlledApplications)) {
			continue;
		}

		if (NumOfServices == 0) {
			configuration.addAllReportsOfApplication(RequestedApplicationID);
			continue;
		}

		for (uint8_t service = 0; service < NumOfServices; service++) {
			const ServiceTypeNum RequestedServiceType = request.read<ServiceTypeNum>();
			const uint8_t NumOfMessages = request.readUint8();

			if (not configuration.checkServiceCanBeAdded(request, RequestedApplicationID, NumOfMessages, RequestedServiceType)) {
				continue;
			}

			if (NumOfMessages == 0) {
				configuration.addAllReportsOfService(RequestedApplicationID, RequestedServiceType);
				continue;
			}

			for (uint8_t message = 0; message < NumOfMessages; message++) {
				const MessageTypeNum RequestedMessageType = request.read<MessageTypeNum>();

				configuration.checkAndAddReport(request, RequestedApplicationID, RequestedServiceType, RequestedMessageType);
			}
		}
	}
}

void PacketSelectionSubservice::deleteReportTypesFromAppProcessConfiguration(Message& request) {
	if (!request.assertTC(StorageAndRetrievalService::ServiceType, StorageAndRetrievalService::MessageType::DeleteReportTypesFromAppProcessConfiguration)) {
		return;
	}
	const auto RequestedPacketStoreID = request.readFixedString<ECSSPacketStoreIdSize>();
	if (not mainService.packetStoreExists(RequestedPacketStoreID)) {
		ErrorHandler::reportError(request, ErrorHandler::ExecutionStartErrorType::NonExistingPacketStore);
		return;
	}
	auto& configuration = packetStoreAppProcessConfig[RequestedPacketStoreID];

	const uint8_t NumOfApplications = request.readUint8();
	if (NumOfApplications == 0U) {
		configuration.definitions.clear();
		return;
	}

	for (uint8_t app = 0; app < NumOfApplications; app++) {
		const ApplicationProcessId RequestedApplicationID = request.read<ApplicationProcessId>();
		const uint8_t NumOfServices = request.readUint8();

		if (NumOfServices == 0) {
			configuration.deleteApplicationProcess(request, RequestedApplicationID);
			continue;
		}

		if (not configuration.checkApplicationInConfiguration(request, RequestedApplicationID, NumOfServices)) {
			continue;
		}

		for (uint8_t service = 0; service < NumOfServices; service++) {
			const ServiceTypeNum RequestedServiceType = request.read<ServiceTypeNum>();
			const uint8_t NumOfMessages = request.readUint8();

			if (NumOfMessages == 0) {
				configuration.deleteServiceType(request, RequestedApplicationID, RequestedServiceType);
				continue;
			}

			if (not configuration.checkServiceTypeInConfiguration(request, RequestedApplicationID, RequestedServiceType, NumOfMessages)) {
				continue;
			}

			for (uint8_t message = 0; message < NumOfMessages; message++) {
				const MessageTypeNum RequestedMessageType = request.read<MessageTypeNum>();

				configuration.deleteReportType(request, RequestedApplicationID, RequestedServiceType, RequestedMessageType);
			}
		}
	}
}

void PacketSelectionSubservice::reportApplicationProcess(Message& request) {
	if (not request.assertTC(StorageAndRetrievalService::ServiceType, StorageAndRetrievalService::MessageType::ReportApplicationProcess)) {
		return;
	}
	const auto RequestedPacketStoreID = request.readFixedString<ECSSPacketStoreIdSize>();
	if (not mainService.packetStoreExists(RequestedPacketStoreID)) {
		ErrorHandler::reportError(request, ErrorHandler::ExecutionStartErrorType::NonExistingPacketStore);
		return;
	}
	Message report = createTM(StorageAndRetrievalService::MessageType::ApplicationProcessReport);
	report.appendFixedString(RequestedPacketStoreID);
	packetStoreAppProcessConfig[RequestedPacketStoreID].appendContentToReport(report);
	handleMessage(report);
}
