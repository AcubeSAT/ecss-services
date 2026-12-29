#include "Service.hpp"
#include "ServicePool.hpp"

void Service::handleMessage(Message& message) {
	if (not message.finalize()) {
		return;
	}

	platformSpecificHandleMessage(message);

#ifdef SERVICE_STORAGEANDRETRIEVAL
	Services.storageAndRetrieval.storeTelemetry(message, message.timeTag);
#endif

#ifdef SERVICE_REALTIMEFORWARDINGCONTROL
	if (Services.realTimeForwarding.applicationProcessConfiguration.isReportTypeAdded(
	        message.applicationId, message.serviceType, message.messageType)) {
		releaseMessage(message);
	}
#else
	releaseMessage(message);
#endif
}

void Service::sendIdlePacket() {
	Message packet(0, 0, Message::TM, Message::IdleApplicationId);
	releaseMessage(packet);
}
