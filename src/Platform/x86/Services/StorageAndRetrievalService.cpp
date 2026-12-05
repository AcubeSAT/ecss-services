#include "Services/StorageAndRetrievalService.hpp"

void StorageAndRetrievalService::initializeStorageAndRetrievalServiceStructures() {
	PacketStoreId statsId("stats");
	statsId.append(ECSSPacketStoreIdSize - statsId.length(), 0);
	auto& stats = packetStores.emplace(statsId).first->second;
	stats.storageEnabled = true;
	stats.virtualChannel = VirtualChannelLimits.min;
}
