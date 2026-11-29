#include "Helpers/AllReportTypes.hpp"
#include "Services/RealTimeForwardingControlService.hpp"

void RealTimeForwardingControlService::initializeRealTimeForwardingServiceStructures() {
	applicationProcessConfiguration.addAllReportsOfApplication(ApplicationId);
}
