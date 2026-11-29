#include "Services/RealTimeForwardingControlService.hpp"

void RealTimeForwardingControlService::initializeRealTimeForwardingServiceStructures() {
	applicationProcessConfiguration.addAllReportsOfApplication(ApplicationId);
}
