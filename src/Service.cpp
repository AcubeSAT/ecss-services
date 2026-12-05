#include "Service.hpp"
#include "Helpers/TimeGetter.hpp"
#include "ServicePool.hpp"

void Service::handleMessage(Message& message) {
	message.finalize();

	platformSpecificHandleMessage(message);

#ifdef SERVICE_STORAGEANDRETRIEVAL
	Services.storageAndRetrieval.storeTelemetry(message, TimeGetter::getCurrentTimeDefaultCUC());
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
