#include "Services/StorageAndRetrievalService.hpp"

void StorageAndRetrievalService::initializeStorageAndRetrievalServiceStructures() {
	PacketStoreId statsId("stats");
	statsId.append(ECSSPacketStoreIdSize - statsId.length(), 0);
	PacketStore packetStore;
	packetStore.storageEnabled = true;
	packetStores.insert({statsId, packetStore});
}
