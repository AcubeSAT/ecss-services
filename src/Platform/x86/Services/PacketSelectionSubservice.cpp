#include "Services/PacketSelectionSubservice.hpp"

void PacketSelectionSubservice::initializePacketSelectionSubServiceStructures() {
	PacketStoreId statsId("stats");
	statsId.append(ECSSPacketStoreIdSize - statsId.length(), 0);
	ApplicationProcessConfiguration config;
	config.addAllReportsOfApplication(ApplicationId);
	packetStoreAppProcessConfig.insert({statsId, config});
}
