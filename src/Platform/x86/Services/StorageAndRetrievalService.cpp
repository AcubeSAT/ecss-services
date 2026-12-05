#include "Services/StorageAndRetrievalService.hpp"
#include <Logger.hpp>

void StorageAndRetrievalService::initializeStorageAndRetrievalServiceStructures() {
	PacketStoreId statsId("stats");
	statsId.append(ECSSPacketStoreIdSize - statsId.length(), 0);
	PacketStore packetStore;
	packetStore.storageEnabled = true;
	packetStores.insert({statsId, packetStore});
}

void StorageAndRetrievalService::releaseRetrievedPacket(Message& packet, VirtualChannel virtualChannel) {
	LOG_DEBUG << "Retrieved packet on virtual channel " << static_cast<int>(virtualChannel); // Ignore-MISRA
	releaseMessage(packet);
}
