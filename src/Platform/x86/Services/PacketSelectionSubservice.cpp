#include "Services/PacketSelectionSubservice.hpp"

void PacketSelectionSubservice::initializePacketSelectionSubServiceStructures() {
	PacketStoreId statsId("stats");
	statsId.append(ECSSPacketStoreIdSize - statsId.length(), 0);
	packetStoreAppProcessConfig.emplace(statsId).first->second.addAllReportsOfApplication(ApplicationId);
}
