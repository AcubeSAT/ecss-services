#include "Services/StorageAndRetrievalService.hpp"
#include <algorithm>
#include "Helpers/TimeGetter.hpp"

PacketStoreId StorageAndRetrievalService::readPacketStoreId(Message& message) {
	return message.readFixedString<ECSSPacketStoreIdSize>();
}

void StorageAndRetrievalService::deleteContentUntil(const PacketStoreId& packetStoreId,
                                                    const Time::DefaultCUC& timeLimit) {
	auto& packetStore = packetStores[packetStoreId];
	auto& telemetryPackets = packetStore.storedTelemetryPackets;
	while (not telemetryPackets.empty() and telemetryPackets.front().first <= timeLimit) {
		removeOldestPacket(packetStore);
	}
}

void StorageAndRetrievalService::copyFromTagToTag(Message& request) {
	const Time::DefaultCUC startTime(request.read<Time::DefaultCUC>());
	const Time::DefaultCUC endTime(request.read<Time::DefaultCUC>());

	auto fromPacketStoreId = readPacketStoreId(request);
	auto toPacketStoreId = readPacketStoreId(request);

	if (failedFromTagToTag(fromPacketStoreId, toPacketStoreId, startTime, endTime, request)) {
		return;
	}

	for (auto& packet: packetStores[fromPacketStoreId].storedTelemetryPackets) {
		if (packet.first < startTime) {
			continue;
		}
		if (packet.first > endTime) {
			break;
		}
		packetStores[toPacketStoreId].storedTelemetryPackets.push_back(packet);
	}
}

void StorageAndRetrievalService::copyAfterTimeTag(Message& request) {
	const Time::DefaultCUC startTime(request.read<Time::DefaultCUC>());

	auto fromPacketStoreId = readPacketStoreId(request);
	auto toPacketStoreId = readPacketStoreId(request);

	if (failedAfterTimeTag(fromPacketStoreId, toPacketStoreId, startTime, request)) {
		return;
	}

	for (auto& packet: packetStores[fromPacketStoreId].storedTelemetryPackets) {
		if (packet.first < startTime) {
			continue;
		}
		packetStores[toPacketStoreId].storedTelemetryPackets.push_back(packet);
	}
}

void StorageAndRetrievalService::copyBeforeTimeTag(Message& request) {
	const Time::DefaultCUC endTime(request.read<Time::DefaultCUC>());

	auto fromPacketStoreId = readPacketStoreId(request);
	auto toPacketStoreId = readPacketStoreId(request);

	if (failedBeforeTimeTag(fromPacketStoreId, toPacketStoreId, endTime, request)) {
		return;
	}

	for (auto& packet: packetStores[fromPacketStoreId].storedTelemetryPackets) {
		if (packet.first > endTime) {
			break;
		}
		packetStores[toPacketStoreId].storedTelemetryPackets.push_back(packet);
	}
}

bool StorageAndRetrievalService::checkPacketStores(const PacketStoreId& fromPacketStoreId,
                                                   const PacketStoreId& toPacketStoreId,
                                                   const Message& request) {
	if (packetStores.find(fromPacketStoreId) == packetStores.end() or
	    packetStores.find(toPacketStoreId) == packetStores.end()) {
		ErrorHandler::reportError(request, ErrorHandler::ExecutionStartErrorType::NonExistingPacketStore);
		return false;
	}
	return true;
}

bool StorageAndRetrievalService::checkTimeWindow(const Time::DefaultCUC& startTime, const Time::DefaultCUC& endTime, const Message& request) {
	if (startTime >= endTime) {
		ErrorHandler::reportError(request, ErrorHandler::ExecutionStartErrorType::InvalidTimeWindow);
		return true;
	}
	return false;
}

bool StorageAndRetrievalService::checkDestinationPacketStore(const PacketStoreId& toPacketStoreId,
                                                             const Message& request) {
	if (not packetStores[toPacketStoreId].storedTelemetryPackets.empty()) {
		ErrorHandler::reportError(request, ErrorHandler::ExecutionStartErrorType::DestinationPacketStoreNotEmtpy);
		return true;
	}
	return false;
}

bool StorageAndRetrievalService::noTimestampInTimeWindow(const PacketStoreId& fromPacketStoreId,
                                                         const Time::DefaultCUC& startTime, const Time::DefaultCUC& endTime, const Message& request) {
	if (endTime < packetStores[fromPacketStoreId].storedTelemetryPackets.front().first ||
	    startTime > packetStores[fromPacketStoreId].storedTelemetryPackets.back().first) {
		ErrorHandler::reportError(request, ErrorHandler::ExecutionStartErrorType::CopyOfPacketsFailed);
		return true;
	}
	return false;
}

bool StorageAndRetrievalService::noTimestampInTimeWindow(const PacketStoreId& fromPacketStoreId,
                                                         const Time::DefaultCUC& timeTag, const Message& request, bool isAfterTimeTag) {
	if (isAfterTimeTag) {
		if (timeTag > packetStores[fromPacketStoreId].storedTelemetryPackets.back().first) {
			ErrorHandler::reportError(request, ErrorHandler::ExecutionStartErrorType::CopyOfPacketsFailed);
			return true;
		}
	} else if (timeTag < packetStores[fromPacketStoreId].storedTelemetryPackets.front().first) {
		ErrorHandler::reportError(request, ErrorHandler::ExecutionStartErrorType::CopyOfPacketsFailed);
		return true;
	}
	return false;
}

bool StorageAndRetrievalService::failedFromTagToTag(const PacketStoreId& fromPacketStoreId,
                                                    const PacketStoreId& toPacketStoreId,
                                                    const Time::DefaultCUC& startTime, const Time::DefaultCUC& endTime, const Message& request) {
	return (not checkPacketStores(fromPacketStoreId, toPacketStoreId, request) or
	        checkTimeWindow(startTime, endTime, request) or checkDestinationPacketStore(toPacketStoreId, request) or
	        noTimestampInTimeWindow(fromPacketStoreId, startTime, endTime, request));
}

bool StorageAndRetrievalService::failedAfterTimeTag(const PacketStoreId& fromPacketStoreId,
                                                    const PacketStoreId& toPacketStoreId,
                                                    const Time::DefaultCUC& startTime, const Message& request) {
	return (not checkPacketStores(fromPacketStoreId, toPacketStoreId, request) or
	        checkDestinationPacketStore(toPacketStoreId, request) or
	        noTimestampInTimeWindow(fromPacketStoreId, startTime, request, true));
}

bool StorageAndRetrievalService::failedBeforeTimeTag(const PacketStoreId& fromPacketStoreId,
                                                     const PacketStoreId& toPacketStoreId,
                                                     const Time::DefaultCUC& endTime, const Message& request) {
	return (not checkPacketStores(fromPacketStoreId, toPacketStoreId, request) or
	        checkDestinationPacketStore(toPacketStoreId, request) or
	        noTimestampInTimeWindow(fromPacketStoreId, endTime, request, false));
}

void StorageAndRetrievalService::createContentSummary(Message& report,
                                                      const PacketStoreId& packetStoreId) {
	const Time::DefaultCUC oldestStoredPacketTime(packetStores[packetStoreId].storedTelemetryPackets.front().first);
	report.append<Time::DefaultCUC>(oldestStoredPacketTime);

	const Time::DefaultCUC newestStoredPacketTime(packetStores[packetStoreId].storedTelemetryPackets.back().first);
	report.append<Time::DefaultCUC>(newestStoredPacketTime);

	report.append<Time::DefaultCUC>(packetStores[packetStoreId].openRetrievalStartTimeTag);

	auto filledPercentage1 = static_cast<uint16_t>(static_cast<float>(packetStores[packetStoreId].storedTelemetryPackets.size()) * 100 / // NOLINT(cppcoreguidelines-avoid-magic-numbers)
	                                               ECSSMaxPacketStoreSize);
	report.append<PercentageFilled>(filledPercentage1);

	const uint16_t numOfPacketsToBeTransferred = std::count_if( // NOLINT(cppcoreguidelines-init-variables)
	    std::begin(packetStores[packetStoreId].storedTelemetryPackets),
	    std::end(packetStores[packetStoreId].storedTelemetryPackets), [this, &packetStoreId](const auto& packet) {
		    return packet.first >= packetStores[packetStoreId].openRetrievalStartTimeTag;
	    }) - packetStores[packetStoreId].packetsReleasedAtOpenRetrievalStartTimeTag;
	auto filledPercentage2 = static_cast<uint16_t>(static_cast<float>(numOfPacketsToBeTransferred) * 100 / ECSSMaxPacketStoreSize); // NOLINT(cppcoreguidelines-avoid-magic-numbers)
	report.append<PercentageFilled>(filledPercentage2);
}

bool StorageAndRetrievalService::failedStartOfByTimeRangeRetrieval(
    const PacketStoreId& packetStoreId, Message& request) {
	bool errorFlag = false;

	if (packetStores.find(packetStoreId) == packetStores.end()) {
		ErrorHandler::reportError(request, ErrorHandler::ExecutionStartErrorType::NonExistingPacketStore);
		errorFlag = true;
	} else if (packetStores[packetStoreId].openRetrievalStatus == PacketStore::InProgress) {
		ErrorHandler::reportError(request,
		                          ErrorHandler::ExecutionStartErrorType::GetPacketStoreWithOpenRetrievalInProgress);
		errorFlag = true;
	} else if (packetStores[packetStoreId].byTimeRangeRetrievalStatusEnabled) {
		ErrorHandler::reportError(request, ErrorHandler::ExecutionStartErrorType::ByTimeRangeRetrievalAlreadyEnabled);
		errorFlag = true;
	}
	if (errorFlag) {
		uint16_t const numberOfBytesToSkip = 8;
		request.skipBytes(numberOfBytesToSkip);
		return true;
	}
	return false;
}

void StorageAndRetrievalService::addPacketStore(const PacketStoreId& packetStoreId,
                                                const PacketStore& packetStore) {
	if (packetStoreExists(packetStoreId)) {
		return;
	}
	if (not ASSERT_INTERNAL(not packetStores.full(), ErrorHandler::InternalErrorType::MapFull)) {
		return;
	}
	packetStores.emplace(packetStoreId, packetStore);
}

void StorageAndRetrievalService::pushTelemetryToPacketStore(PacketStore& packetStore, const Message& message,
                                                            Time::DefaultCUC timestamp) {
	if (packetStore.storedTelemetryPackets.full()) {
		if (packetStore.packetStoreType == PacketStore::Bounded) {
			return;
		}
		removeOldestPacket(packetStore);
	}
	auto& storedPacket = packetStore.storedTelemetryPackets.emplace_back(timestamp, message);
	if (packetStore.packetStoreType == PacketStore::Bounded and packetStore.storedTelemetryPackets.full()) {
		ErrorHandler::reportInternalError(ErrorHandler::InternalErrorType::PacketStoreFull);
	}

	// While the open retrieval of a packet store is in progress, every newly stored packet that is not older than
	// the open retrieval start time tag is part of the retrieval process, so it is released right away
	// (requirement 6.15.3.4.1b).
	if (packetStore.openRetrievalStatus == PacketStore::InProgress and
	    timestamp >= packetStore.openRetrievalStartTimeTag) {
		releaseOpenRetrievalPacket(packetStore, storedPacket);
	}
	if (packetStore.byTimeRangeRetrievalStatusEnabled and timestamp >= packetStore.retrievalStartTime) {
		releaseMessage(storedPacket.second);
	}
}

void StorageAndRetrievalService::removeOldestPacket(PacketStore& packetStore) {
	auto& releasedAtStartTimeTag = packetStore.packetsReleasedAtOpenRetrievalStartTimeTag;
	if (releasedAtStartTimeTag > 0 and
	    packetStore.storedTelemetryPackets.front().first == packetStore.openRetrievalStartTimeTag) {
		releasedAtStartTimeTag--;
	}
	packetStore.storedTelemetryPackets.pop_front();
}

void StorageAndRetrievalService::releaseOpenRetrievalPacket(PacketStore& packetStore,
                                                            std::pair<Time::DefaultCUC, Message>& storedPacket) {
	releaseMessage(storedPacket.second);
	if (storedPacket.first > packetStore.openRetrievalStartTimeTag) {
		packetStore.openRetrievalStartTimeTag = storedPacket.first;
		packetStore.packetsReleasedAtOpenRetrievalStartTimeTag = 1;
	} else if (storedPacket.first == packetStore.openRetrievalStartTimeTag) {
		packetStore.packetsReleasedAtOpenRetrievalStartTimeTag++;
	}
}

void StorageAndRetrievalService::endByTimeRangeRetrieval(PacketStore& packetStore) {
	packetStore.byTimeRangeRetrievalStatusEnabled = false;
	packetStore.retrievalStartTime = Time::DefaultCUC(0);
	packetStore.retrievalEndTime = Time::DefaultCUC(0);
}

void StorageAndRetrievalService::storeTelemetry(const Message& message, Time::DefaultCUC timestamp) {
	for (auto& packetStore: packetStores) {
		if (packetStore.second.byTimeRangeRetrievalStatusEnabled and timestamp > packetStore.second.retrievalEndTime) {
			endByTimeRangeRetrieval(packetStore.second);
		}
		if (not packetStore.second.storageEnabled) {
			continue;
		}
		const auto configuration = packetSelection.packetStoreAppProcessConfig.find(packetStore.first);
		if (configuration == packetSelection.packetStoreAppProcessConfig.end()) {
			continue;
		}
		if (not configuration->second.isReportTypeAdded(message.applicationId, message.serviceType,
		                                                message.messageType)) {
			continue;
		}
		pushTelemetryToPacketStore(packetStore.second, message, timestamp);
	}
}

void StorageAndRetrievalService::resetPacketStores() {
	packetStores.clear();
	packetSelection.packetStoreAppProcessConfig.clear();
}

NumOfPacketStores StorageAndRetrievalService::currentNumberOfPacketStores() {
	return packetStores.size();
}

PacketStore& StorageAndRetrievalService::getPacketStore(const PacketStoreId& packetStoreId) {
	auto packetStore = packetStores.find(packetStoreId);
	if (not ASSERT_INTERNAL(packetStore != packetStores.end(), ErrorHandler::InternalErrorType::ElementNotInArray)) {
		// TODO(#59): Proper error handling if assert fails
	}
	return packetStore->second;
}

bool StorageAndRetrievalService::packetStoreExists(const PacketStoreId& packetStoreId) {
	return packetStores.find(packetStoreId) != packetStores.end();
}

void StorageAndRetrievalService::executeOnPacketStores(Message& request,
                                                       const std::function<void(PacketStore&)>& function) {
	const NumOfPacketStores numOfPacketStores = request.readUint16();
	if (numOfPacketStores == 0) {
		for (auto& packetStore: packetStores) {
			function(packetStore.second);
		}
		return;
	}

	for (NumOfPacketStores i = 0; i < numOfPacketStores; i++) {
		auto packetStoreId = readPacketStoreId(request);
		auto packetStore = packetStores.find(packetStoreId);
		if (packetStore == packetStores.end()) {
			ErrorHandler::reportError(request, ErrorHandler::ExecutionStartErrorType::NonExistingPacketStore);
			continue;
		}
		function(packetStores[packetStoreId]);
	}
}

void StorageAndRetrievalService::enableStorageFunction(Message& request) {
	if (!request.assertTC(ServiceType, MessageType::EnableStorageInPacketStores)) {
		return;
	}

	executeOnPacketStores(request, [](PacketStore& p) { p.storageEnabled = true; });
}

void StorageAndRetrievalService::disableStorageFunction(Message& request) {
	if (!request.assertTC(ServiceType, MessageType::DisableStorageInPacketStores)) {
		return;
	}

	executeOnPacketStores(request, [](PacketStore& p) { p.storageEnabled = false; });
}

void StorageAndRetrievalService::startByTimeRangeRetrieval(Message& request) {
	if (!request.assertTC(ServiceType, MessageType::StartByTimeRangeRetrieval)) {
		return;
	}

	const NumOfPacketStores numOfPacketStores = request.readUint16();

	for (NumOfPacketStores i = 0; i < numOfPacketStores; i++) {
		auto packetStoreId = readPacketStoreId(request);
		if (failedStartOfByTimeRangeRetrieval(packetStoreId, request)) {
			continue;
		}
		const Time::DefaultCUC retrievalStartTime(request.read<Time::DefaultCUC>());
		const Time::DefaultCUC retrievalEndTime(request.read<Time::DefaultCUC>());

		if (retrievalStartTime >= retrievalEndTime) { //cppcheck-suppress knownConditionTrueFalse
			ErrorHandler::reportError(request, ErrorHandler::ExecutionStartErrorType::InvalidTimeWindow);
			continue;
		}

		auto& packetStore = packetStores[packetStoreId];

		// Requirement 6.15.3.5.2d(4): a time window that lies entirely in the past and contains no stored packet
		// can never yield any packet, so the instruction is rejected.
		const bool timeWindowContainsPackets =
		    std::any_of(packetStore.storedTelemetryPackets.begin(), packetStore.storedTelemetryPackets.end(),
		                [retrievalStartTime, retrievalEndTime](const auto& storedPacket) {
			                return storedPacket.first >= retrievalStartTime and storedPacket.first <= retrievalEndTime;
		                });
		const bool timeWindowInThePast = retrievalEndTime < TimeGetter::getCurrentTimeDefaultCUC();
		if (timeWindowInThePast and not timeWindowContainsPackets) {
			ErrorHandler::reportError(request, ErrorHandler::ExecutionStartErrorType::ByTimeRangeRetrievalTimeWindowInThePast);
			continue;
		}

		packetStore.byTimeRangeRetrievalStatusEnabled = true;
		packetStore.retrievalStartTime = retrievalStartTime;
		packetStore.retrievalEndTime = retrievalEndTime;

		// Every packet already stored within the requested time window is released at once. Packets are stored
		// chronologically, so the iteration skips the packets that are older than the window and stops at the first
		// packet beyond it.
		for (auto& storedPacket: packetStore.storedTelemetryPackets) {
			if (storedPacket.first > retrievalEndTime) {
				break;
			}
			if (storedPacket.first < retrievalStartTime) {
				continue;
			}
			releaseMessage(storedPacket.second);
		}

		if (timeWindowInThePast) {
			endByTimeRangeRetrieval(packetStore);
		}
	}
}

void StorageAndRetrievalService::deletePacketStoreContent(Message& request) {
	if (!request.assertTC(ServiceType, MessageType::DeletePacketStoreContent)) {
		return;
	}

	const Time::DefaultCUC timeLimit = request.read<Time::DefaultCUC>();
	const NumOfPacketStores numOfPacketStores = request.readUint16();

	if (numOfPacketStores == 0) {
		for (const auto& packetStore: packetStores) {
			if (packetStore.second.byTimeRangeRetrievalStatusEnabled) {
				ErrorHandler::reportError(
				    request, ErrorHandler::ExecutionStartErrorType::SetPacketStoreWithByTimeRangeRetrieval);
				continue;
			}
			if (packetStore.second.openRetrievalStatus == PacketStore::InProgress) {
				ErrorHandler::reportError(
				    request, ErrorHandler::ExecutionStartErrorType::SetPacketStoreWithOpenRetrievalInProgress);
				continue;
			}
			deleteContentUntil(packetStore.first, timeLimit);
		}
		return;
	}
	for (NumOfPacketStores i = 0; i < numOfPacketStores; i++) {
		auto packetStoreId = readPacketStoreId(request);
		if (packetStores.find(packetStoreId) == packetStores.end()) {
			ErrorHandler::reportError(request, ErrorHandler::ExecutionStartErrorType::NonExistingPacketStore);
			continue;
		}
		if (packetStores[packetStoreId].byTimeRangeRetrievalStatusEnabled) {
			ErrorHandler::reportError(request,
			                          ErrorHandler::ExecutionStartErrorType::SetPacketStoreWithByTimeRangeRetrieval);
			continue;
		}
		if (packetStores[packetStoreId].openRetrievalStatus == PacketStore::InProgress) {
			ErrorHandler::reportError(request,
			                          ErrorHandler::ExecutionStartErrorType::SetPacketStoreWithOpenRetrievalInProgress);
			continue;
		}
		deleteContentUntil(packetStoreId, timeLimit);
	}
}

void StorageAndRetrievalService::packetStoreContentSummaryReport(Message& request) {
	if (!request.assertTC(ServiceType, MessageType::ReportContentSummaryOfPacketStores)) {
		return;
	}

	Message report = createTM(PacketStoreContentSummaryReport);
	NumOfPacketStores numOfPacketStores = request.readUint16();

	if (numOfPacketStores == 0) {
		report.appendUint16(packetStores.size());
		for (const auto& packetStore: packetStores) {
			auto packetStoreId = packetStore.first;
			report.appendString(packetStoreId);
			createContentSummary(report, packetStoreId);
		}
		handleMessage(report);
		return;
	}
	NumOfPacketStores numOfValidPacketStores = 0;
	for (NumOfPacketStores i = 0; i < numOfPacketStores; i++) {
		auto packetStoreId = readPacketStoreId(request);
		if (packetStores.find(packetStoreId) != packetStores.end()) {
			numOfValidPacketStores++;
		}
	}
	report.appendUint16(numOfValidPacketStores);
	request.resetRead();
	numOfPacketStores = request.readUint16();

	for (NumOfPacketStores i = 0; i < numOfPacketStores; i++) {
		auto packetStoreId = readPacketStoreId(request);
		if (packetStores.find(packetStoreId) == packetStores.end()) {
			ErrorHandler::reportError(request, ErrorHandler::ExecutionStartErrorType::NonExistingPacketStore);
			continue;
		}
		report.appendString(packetStoreId);
		createContentSummary(report, packetStoreId);
	}
	handleMessage(report);
}

void StorageAndRetrievalService::changeOpenRetrievalStartTimeTag(Message& request) {
	if (!request.assertTC(ServiceType, MessageType::ChangeOpenRetrievalStartingTime)) {
		return;
	}

	const Time::DefaultCUC newStartTimeTag = request.read<Time::DefaultCUC>();

	if (newStartTimeTag > TimeGetter::getCurrentTimeDefaultCUC()) {
		ErrorHandler::reportError(request, ErrorHandler::ExecutionStartErrorType::NewStartTimeTagIsInTheFuture);
		return;
	}

	const NumOfPacketStores numOfPacketStores = request.readUint16();
	if (numOfPacketStores == 0) {
		for (auto& packetStore: packetStores) {
			if (packetStore.second.openRetrievalStatus == PacketStore::InProgress) {
				ErrorHandler::reportError(
				    request, ErrorHandler::ExecutionStartErrorType::SetPacketStoreWithOpenRetrievalInProgress);
				continue;
			}
			packetStore.second.openRetrievalStartTimeTag = newStartTimeTag;
			packetStore.second.packetsReleasedAtOpenRetrievalStartTimeTag = 0;
		}
		return;
	}

	for (NumOfPacketStores i = 0; i < numOfPacketStores; i++) {
		auto packetStoreId = readPacketStoreId(request);
		if (packetStores.find(packetStoreId) == packetStores.end()) {
			ErrorHandler::reportError(request, ErrorHandler::ExecutionStartErrorType::NonExistingPacketStore);
			continue;
		}
		if (packetStores[packetStoreId].openRetrievalStatus == PacketStore::InProgress) {
			ErrorHandler::reportError(request,
			                          ErrorHandler::ExecutionStartErrorType::SetPacketStoreWithOpenRetrievalInProgress);
			continue;
		}
		packetStores[packetStoreId].openRetrievalStartTimeTag = newStartTimeTag;
		packetStores[packetStoreId].packetsReleasedAtOpenRetrievalStartTimeTag = 0;
	}
}

bool StorageAndRetrievalService::resumeOpenRetrieval(PacketStore& packetStore, const Message& request) {
	if (packetStore.byTimeRangeRetrievalStatusEnabled) {
		ErrorHandler::reportError(request,
		                          ErrorHandler::ExecutionStartErrorType::SetPacketStoreWithByTimeRangeRetrieval);
		return false;
	}
	packetStore.openRetrievalStatus = PacketStore::InProgress;

	// Packets are stored chronologically, so releasing every packet from the open retrieval start time tag
	// onwards only requires skipping the packets that are older than the tag, and the packets at the tag that the
	// open retrieval has released.
	const Time::DefaultCUC startTimeTag = packetStore.openRetrievalStartTimeTag;
	auto releasedAtStartTimeTag = packetStore.packetsReleasedAtOpenRetrievalStartTimeTag;
	for (auto& storedPacket: packetStore.storedTelemetryPackets) {
		if (storedPacket.first < startTimeTag) {
			continue;
		}
		if (releasedAtStartTimeTag > 0 and storedPacket.first == startTimeTag) {
			releasedAtStartTimeTag--;
			continue;
		}
		releaseOpenRetrievalPacket(packetStore, storedPacket);
	}
	return true;
}

void StorageAndRetrievalService::resumeOpenRetrievalOfPacketStores(Message& request) {
	if (!request.assertTC(ServiceType, MessageType::ResumeOpenRetrievalOfPacketStores)) {
		return;
	}

	const NumOfPacketStores numOfPacketStores = request.readUint16();
	if (numOfPacketStores == 0) {
		// Instruction to resume the open retrieval of all packet stores: once the packets stored before the start
		// of the request execution have been released, the open retrieval status returns to "suspended", as per
		// requirement 6.15.3.4.3h(3).
		for (auto& packetStore: packetStores) {
			if (resumeOpenRetrieval(packetStore.second, request)) {
				packetStore.second.openRetrievalStatus = PacketStore::Suspended;
			}
		}
		return;
	}

	for (NumOfPacketStores i = 0; i < numOfPacketStores; i++) {
		auto packetStoreId = readPacketStoreId(request);
		auto packetStore = packetStores.find(packetStoreId);
		if (packetStore == packetStores.end()) {
			ErrorHandler::reportError(request, ErrorHandler::ExecutionStartErrorType::NonExistingPacketStore);
			continue;
		}
		// Per-store instructions leave the open retrieval status "in progress" (requirement 6.15.3.4.3g), so
		// packets stored from now on are released as they arrive, until the open retrieval is suspended.
		resumeOpenRetrieval(packetStore->second, request);
	}
}

void StorageAndRetrievalService::suspendOpenRetrievalOfPacketStores(Message& request) {
	if (!request.assertTC(ServiceType, MessageType::SuspendOpenRetrievalOfPacketStores)) {
		return;
	}

	const NumOfPacketStores numOfPacketStores = request.readUint16();
	if (numOfPacketStores == 0) {
		for (auto& packetStore: packetStores) {
			packetStore.second.openRetrievalStatus = PacketStore::Suspended;
		}
		return;
	}
	for (NumOfPacketStores i = 0; i < numOfPacketStores; i++) {
		auto packetStoreId = readPacketStoreId(request);
		if (packetStores.find(packetStoreId) == packetStores.end()) {
			ErrorHandler::reportError(request, ErrorHandler::ExecutionStartErrorType::NonExistingPacketStore);
			continue;
		}
		packetStores[packetStoreId].openRetrievalStatus = PacketStore::Suspended;
	}
}

void StorageAndRetrievalService::abortByTimeRangeRetrieval(Message& request) {
	if (!request.assertTC(ServiceType, MessageType::AbortByTimeRangeRetrieval)) {
		return;
	}

	const NumOfPacketStores numOfPacketStores = request.readUint16();
	if (numOfPacketStores == 0) {
		for (auto& packetStore: packetStores) {
			packetStore.second.byTimeRangeRetrievalStatusEnabled = false;
		}
		return;
	}
	for (NumOfPacketStores i = 0; i < numOfPacketStores; i++) {
		auto packetStoreId = readPacketStoreId(request);
		if (packetStores.find(packetStoreId) == packetStores.end()) {
			ErrorHandler::reportError(request, ErrorHandler::ExecutionStartErrorType::NonExistingPacketStore);
			continue;
		}
		packetStores[packetStoreId].byTimeRangeRetrievalStatusEnabled = false;
	}
}

void StorageAndRetrievalService::packetStoresStatusReport(const Message& request) {
	if (!request.assertTC(ServiceType, MessageType::ReportStatusOfPacketStores)) {
		return;
	}

	Message report = createTM(PacketStoresStatusReport);
	report.appendUint16(packetStores.size());
	for (const auto& packetStore: packetStores) {
		auto packetStoreId = packetStore.first;
		report.appendString(packetStoreId);
		report.appendBoolean(packetStore.second.storageEnabled);
		report.appendEnum8(packetStore.second.openRetrievalStatus);
		report.appendBoolean(packetStore.second.byTimeRangeRetrievalStatusEnabled);
	}
	handleMessage(report);
}

void StorageAndRetrievalService::createPacketStores(Message& request) {
	if (!request.assertTC(ServiceType, MessageType::CreatePacketStores)) {
		return;
	}

	const NumOfPacketStores numOfPacketStores = request.readUint16();
	for (NumOfPacketStores i = 0; i < numOfPacketStores; i++) {
		if (packetStores.size() >= ECSSMaxPacketStores) {
			ErrorHandler::reportError(request, ErrorHandler::ExecutionStartErrorType::MaxNumberOfPacketStoresReached);
			return;
		}
		auto idToCreate = readPacketStoreId(request);

		if (packetStores.find(idToCreate) != packetStores.end()) {
			uint16_t const numberOfBytesToSkip = 4;
			request.skipBytes(numberOfBytesToSkip);
			ErrorHandler::reportError(request, ErrorHandler::ExecutionStartErrorType::AlreadyExistingPacketStore);
			continue;
		}
		const PacketStoreSize packetStoreSize = request.read<PacketStoreSize>();
		const PacketStoreType typeCode = request.read<PacketStoreType>();
		const PacketStore::PacketStoreType packetStoreType = (typeCode == 0) ? PacketStore::Circular : PacketStore::Bounded;
		const VirtualChannel virtualChannel = request.read<VirtualChannel>();

		if (virtualChannel < VirtualChannelLimits.min or virtualChannel > VirtualChannelLimits.max) {
			ErrorHandler::reportError(request, ErrorHandler::ExecutionStartErrorType::InvalidVirtualChannel);
			continue;
		}
		auto& newPacketStore = packetStores[idToCreate];
		newPacketStore.sizeInBytes = packetStoreSize;
		newPacketStore.packetStoreType = packetStoreType;
		newPacketStore.virtualChannel = virtualChannel;
	}
}

void StorageAndRetrievalService::deletePacketStores(Message& request) {
	if (!request.assertTC(ServiceType, MessageType::DeletePacketStores)) {
		return;
	}

	const NumOfPacketStores numOfPacketStores = request.readUint16();
	if (numOfPacketStores == 0) {
		NumOfPacketStores numOfPacketStoresToDelete = 0; // NOLINT(misc-const-correctness)
		etl::array<etl::string<ECSSPacketStoreIdSize>, ECSSMaxPacketStores> packetStoresToDelete = {};

		packetStoresToDelete.fill(PacketStoreId(""));
		for (const auto& packetStore: packetStores) {
			if (packetStore.second.storageEnabled) {
				ErrorHandler::reportError(
				    request, ErrorHandler::ExecutionStartErrorType::DeletionOfPacketStoreWithStorageStatusEnabled);
				continue;
			}
			if (packetStore.second.byTimeRangeRetrievalStatusEnabled) {
				ErrorHandler::reportError(
				    request, ErrorHandler::ExecutionStartErrorType::DeletionOfPacketWithByTimeRangeRetrieval);
				continue;
			}
			if (packetStore.second.openRetrievalStatus == PacketStore::InProgress) {
				ErrorHandler::reportError(
				    request, ErrorHandler::ExecutionStartErrorType::DeletionOfPacketWithOpenRetrievalInProgress);
				continue;
			}
			packetStoresToDelete[numOfPacketStoresToDelete] = packetStore.first;
			numOfPacketStoresToDelete++;
		}
		for (NumOfPacketStores l = 0; l < numOfPacketStoresToDelete; l++) {
			etl::array<uint8_t, ECSSPacketStoreIdSize> data = {};
			etl::string<ECSSPacketStoreIdSize> idToDelete = packetStoresToDelete[l];
			std::copy(idToDelete.begin(), idToDelete.end(), data.data());
			const PacketStoreId key(data.data());
			packetStores.erase(key);
			packetSelection.packetStoreAppProcessConfig.erase(key);
		}
		return;
	}

	for (NumOfPacketStores i = 0; i < numOfPacketStores; i++) {
		auto idToDelete = readPacketStoreId(request);
		if (packetStores.find(idToDelete) == packetStores.end()) {
			ErrorHandler::reportError(request, ErrorHandler::ExecutionStartErrorType::NonExistingPacketStore);
			continue;
		}
		const auto& packetStore = packetStores[idToDelete];

		if (packetStore.storageEnabled) {
			ErrorHandler::reportError(
			    request, ErrorHandler::ExecutionStartErrorType::DeletionOfPacketStoreWithStorageStatusEnabled);
			continue;
		}
		if (packetStore.byTimeRangeRetrievalStatusEnabled) {
			ErrorHandler::reportError(request,
			                          ErrorHandler::ExecutionStartErrorType::DeletionOfPacketWithByTimeRangeRetrieval);
			continue;
		}
		if (packetStore.openRetrievalStatus == PacketStore::InProgress) {
			ErrorHandler::reportError(
			    request, ErrorHandler::ExecutionStartErrorType::DeletionOfPacketWithOpenRetrievalInProgress);
			continue;
		}
		packetStores.erase(idToDelete);
		packetSelection.packetStoreAppProcessConfig.erase(idToDelete);
	}
}

void StorageAndRetrievalService::packetStoreConfigurationReport(const Message& request) {
	if (!request.assertTC(ServiceType, MessageType::ReportConfigurationOfPacketStores)) {
		return;
	}
	Message report = createTM(PacketStoreConfigurationReport);

	report.appendUint16(packetStores.size());
	for (const auto& packetStore: packetStores) {
		auto packetStoreId = packetStore.first;
		report.appendString(packetStoreId);
		report.appendUint16(packetStore.second.sizeInBytes);
		const PacketStoreType typeCode = (packetStore.second.packetStoreType == PacketStore::Circular) ? 0 : 1;
		report.append<PacketStoreType>(typeCode);
		report.append<VirtualChannel>(packetStore.second.virtualChannel);
	}
	handleMessage(report);
}

void StorageAndRetrievalService::copyPacketsInTimeWindow(Message& request) {
	if (!request.assertTC(ServiceType, MessageType::CopyPacketsInTimeWindow)) {
		return;
	}

	uint8_t const typeOfTimeWindow = request.readEnum8();
	switch (typeOfTimeWindow) {
		case FromTagToTag:
			copyFromTagToTag(request);
			break;
		case AfterTimeTag:
			copyAfterTimeTag(request);
			break;
		case BeforeTimeTag:
			copyBeforeTimeTag(request);
			break;
		default:
			ErrorHandler::reportError(request, ErrorHandler::ExecutionStartErrorType::InvalidTimeWindow);
			break;
	}
}

void StorageAndRetrievalService::resizePacketStores(Message& request) {
	if (!request.assertTC(ServiceType, MessageType::ResizePacketStores)) {
		return;
	}

	const NumOfPacketStores numOfPacketStores = request.readUint16();
	for (NumOfPacketStores i = 0; i < numOfPacketStores; i++) {
		auto packetStoreId = readPacketStoreId(request);
		const PacketStoreSize packetStoreSize = request.read<PacketStoreSize>(); // In bytes
		if (packetStores.find(packetStoreId) == packetStores.end()) {
			ErrorHandler::reportError(request, ErrorHandler::ExecutionStartErrorType::NonExistingPacketStore);
			continue;
		}
		auto& packetStore = packetStores[packetStoreId];

		if (packetStoreSize >= ECSSMaxPacketStoreSizeInBytes) {
			ErrorHandler::reportError(request, ErrorHandler::ExecutionStartErrorType::UnableToHandlePacketStoreSize);
			continue;
		}
		if (packetStore.storageEnabled) {
			ErrorHandler::reportError(request,
			                          ErrorHandler::ExecutionStartErrorType::GetPacketStoreWithStorageStatusEnabled);
			continue;
		}
		if (packetStore.openRetrievalStatus == PacketStore::InProgress) {
			ErrorHandler::reportError(request,
			                          ErrorHandler::ExecutionStartErrorType::GetPacketStoreWithOpenRetrievalInProgress);
			continue;
		}
		if (packetStore.byTimeRangeRetrievalStatusEnabled) {
			ErrorHandler::reportError(request,
			                          ErrorHandler::ExecutionStartErrorType::GetPacketStoreWithByTimeRangeRetrieval);
			continue;
		}
		packetStore.sizeInBytes = packetStoreSize;
	}
}

void StorageAndRetrievalService::changeTypeToCircular(Message& request) {
	if (!request.assertTC(ServiceType, MessageType::ChangeTypeToCircular)) {
		return;
	}

	auto idToChange = readPacketStoreId(request);
	if (packetStores.find(idToChange) == packetStores.end()) {
		ErrorHandler::reportError(request, ErrorHandler::ExecutionStartErrorType::NonExistingPacketStore);
		return;
	}
	auto& packetStore = packetStores[idToChange];

	if (packetStore.storageEnabled) {
		ErrorHandler::reportError(request,
		                          ErrorHandler::ExecutionStartErrorType::GetPacketStoreWithStorageStatusEnabled);
		return;
	}
	if (packetStore.byTimeRangeRetrievalStatusEnabled) {
		ErrorHandler::reportError(request,
		                          ErrorHandler::ExecutionStartErrorType::GetPacketStoreWithByTimeRangeRetrieval);
		return;
	}
	if (packetStore.openRetrievalStatus == PacketStore::InProgress) {
		ErrorHandler::reportError(request,
		                          ErrorHandler::ExecutionStartErrorType::GetPacketStoreWithOpenRetrievalInProgress);
		return;
	}
	packetStore.packetStoreType = PacketStore::Circular;
}

void StorageAndRetrievalService::changeTypeToBounded(Message& request) {
	if (!request.assertTC(ServiceType, MessageType::ChangeTypeToBounded)) {
		return;
	}

	auto idToChange = readPacketStoreId(request);
	if (packetStores.find(idToChange) == packetStores.end()) {
		ErrorHandler::reportError(request, ErrorHandler::ExecutionStartErrorType::NonExistingPacketStore);
		return;
	}
	auto& packetStore = packetStores[idToChange];

	if (packetStore.storageEnabled) {
		ErrorHandler::reportError(request,
		                          ErrorHandler::ExecutionStartErrorType::GetPacketStoreWithStorageStatusEnabled);
		return;
	}
	if (packetStore.byTimeRangeRetrievalStatusEnabled) {
		ErrorHandler::reportError(request,
		                          ErrorHandler::ExecutionStartErrorType::GetPacketStoreWithByTimeRangeRetrieval);
		return;
	}
	if (packetStore.openRetrievalStatus == PacketStore::InProgress) {
		ErrorHandler::reportError(request,
		                          ErrorHandler::ExecutionStartErrorType::GetPacketStoreWithOpenRetrievalInProgress);
		return;
	}
	packetStore.packetStoreType = PacketStore::Bounded;
}

void StorageAndRetrievalService::changeVirtualChannel(Message& request) {
	if (!request.assertTC(ServiceType, MessageType::ChangeVirtualChannel)) {
		return;
	}

	auto idToChange = readPacketStoreId(request);
	const VirtualChannel virtualChannel = request.read<VirtualChannel>();
	if (packetStores.find(idToChange) == packetStores.end()) {
		ErrorHandler::reportError(request, ErrorHandler::ExecutionStartErrorType::NonExistingPacketStore);
		return;
	}
	auto& packetStore = packetStores[idToChange];

	if (virtualChannel < VirtualChannelLimits.min or virtualChannel > VirtualChannelLimits.max) {
		ErrorHandler::reportError(request, ErrorHandler::ExecutionStartErrorType::InvalidVirtualChannel);
		return;
	}
	if (packetStore.byTimeRangeRetrievalStatusEnabled) {
		ErrorHandler::reportError(request,
		                          ErrorHandler::ExecutionStartErrorType::GetPacketStoreWithByTimeRangeRetrieval);
		return;
	}
	if (packetStore.openRetrievalStatus == PacketStore::InProgress) {
		ErrorHandler::reportError(request,
		                          ErrorHandler::ExecutionStartErrorType::GetPacketStoreWithOpenRetrievalInProgress);
		return;
	}
	packetStore.virtualChannel = virtualChannel;
}

void StorageAndRetrievalService::execute(Message& request) {
	switch (request.messageType) {
		case EnableStorageInPacketStores:
			enableStorageFunction(request);
			break;
		case DisableStorageInPacketStores:
			disableStorageFunction(request);
			break;
		case AddReportTypesToAppProcessConfiguration:
			packetSelection.addReportTypesToAppProcessConfiguration(request);
			break;
		case DeleteReportTypesFromAppProcessConfiguration:
			packetSelection.deleteReportTypesFromAppProcessConfiguration(request);
			break;
		case ReportApplicationProcess:
			packetSelection.reportApplicationProcess(request);
			break;
		case StartByTimeRangeRetrieval:
			startByTimeRangeRetrieval(request);
			break;
		case DeletePacketStoreContent:
			deletePacketStoreContent(request);
			break;
		case ReportContentSummaryOfPacketStores:
			packetStoreContentSummaryReport(request);
			break;
		case ChangeOpenRetrievalStartingTime:
			changeOpenRetrievalStartTimeTag(request);
			break;
		case ResumeOpenRetrievalOfPacketStores:
			resumeOpenRetrievalOfPacketStores(request);
			break;
		case SuspendOpenRetrievalOfPacketStores:
			suspendOpenRetrievalOfPacketStores(request);
			break;
		case AbortByTimeRangeRetrieval:
			abortByTimeRangeRetrieval(request);
			break;
		case ReportStatusOfPacketStores:
			packetStoresStatusReport(request);
			break;
		case CreatePacketStores:
			createPacketStores(request);
			break;
		case DeletePacketStores:
			deletePacketStores(request);
			break;
		case ReportConfigurationOfPacketStores:
			packetStoreConfigurationReport(request);
			break;
		case CopyPacketsInTimeWindow:
			copyPacketsInTimeWindow(request);
			break;
		case ResizePacketStores:
			resizePacketStores(request);
			break;
		case ChangeTypeToCircular:
			changeTypeToCircular(request);
			break;
		case ChangeTypeToBounded:
			changeTypeToBounded(request);
			break;
		case ChangeVirtualChannel:
			changeVirtualChannel(request);
			break;
		default:
			ErrorHandler::reportInternalError(ErrorHandler::OtherMessageType);
			break;
	}
}
