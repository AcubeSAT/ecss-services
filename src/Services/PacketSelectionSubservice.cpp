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
	packetStoreAppProcessConfig[RequestedPacketStoreID].addReportTypes(request, controlledApplications);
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
	packetStoreAppProcessConfig[RequestedPacketStoreID].deleteReportTypes(request);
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
