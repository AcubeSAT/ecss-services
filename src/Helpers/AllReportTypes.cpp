#include <algorithm>
#include <iterator>
#include "ECSS_Configuration.hpp"
#include "ECSS_Definitions.hpp"
#include "Helpers/AllReportTypes.hpp"
#include "Services/DummyService.hpp"
#include "Services/EventActionService.hpp"
#include "Services/EventReportService.hpp"
#include "Services/FileManagementService.hpp"
#include "Services/HousekeepingService.hpp"
#include "Services/LargePacketTransferService.hpp"
#include "Services/MemoryManagementService.hpp"
#include "Services/OnBoardMonitoringService.hpp"
#include "Services/ParameterService.hpp"
#include "Services/ParameterStatisticsService.hpp"
#include "Services/RealTimeForwardingControlService.hpp"
#include "Services/RequestVerificationService.hpp"
#include "Services/StorageAndRetrievalService.hpp"
#include "Services/TestService.hpp"
#include "Services/TimeBasedSchedulingService.hpp"
#include "etl/algorithm.h"

namespace AllReportTypes {
	[[maybe_unused]] constexpr MessageTypeNum ST01Reports[] = {
	    RequestVerificationService::MessageType::FailedAcceptanceReport,
	    RequestVerificationService::MessageType::FailedCompletionOfExecution,
	    RequestVerificationService::MessageType::FailedProgressOfExecution,
	    RequestVerificationService::MessageType::FailedRoutingReport,
	    RequestVerificationService::MessageType::FailedStartOfExecution,
	    RequestVerificationService::MessageType::SuccessfulAcceptanceReport,
	    RequestVerificationService::MessageType::SuccessfulCompletionOfExecution,
	    RequestVerificationService::MessageType::SuccessfulProgressOfExecution,
	    RequestVerificationService::MessageType::SuccessfulStartOfExecution};

	[[maybe_unused]] constexpr MessageTypeNum ST03Reports[] = {
	    HousekeepingService::MessageType::HousekeepingParametersReport,
	    HousekeepingService::MessageType::HousekeepingPeriodicPropertiesReport,
	    HousekeepingService::MessageType::HousekeepingStructuresReport};

	[[maybe_unused]] constexpr MessageTypeNum ST04Reports[] = {
	    ParameterStatisticsService::MessageType::ParameterStatisticsDefinitionsReport,
	    ParameterStatisticsService::MessageType::ParameterStatisticsReport};

	[[maybe_unused]] constexpr MessageTypeNum ST05Reports[] = {
	    EventReportService::MessageType::HighSeverityAnomalyReport,
	    EventReportService::MessageType::DisabledListEventReport,
	    EventReportService::MessageType::InformativeEventReport,
	    EventReportService::MessageType::LowSeverityAnomalyReport,
	    EventReportService::MessageType::MediumSeverityAnomalyReport};

	[[maybe_unused]] constexpr MessageTypeNum ST06Reports[] = {
	    MemoryManagementService::MessageType::CheckRawMemoryDataReport,
#ifdef SERVICE_MEMORY_OBJECTS
	    MemoryManagementService::MessageType::CheckedObjectMemoryDataReport,
	    MemoryManagementService::MessageType::DumpedObjectMemoryDataReport,
#endif
	    MemoryManagementService::MessageType::DumpRawMemoryDataReport};

	[[maybe_unused]] constexpr MessageTypeNum ST11Reports[] = {
	    TimeBasedSchedulingService::MessageType::TimeBasedScheduleReportById,
	    TimeBasedSchedulingService::MessageType::TimeBasedScheduledSummaryReport};

	[[maybe_unused]] constexpr MessageTypeNum ST12Reports[] = {
	    OnBoardMonitoringService::MessageType::ParameterMonitoringDefinitionReport,
	    OnBoardMonitoringService::MessageType::OutOfLimitsReport,
	    OnBoardMonitoringService::MessageType::CheckTransitionReport,
	    OnBoardMonitoringService::MessageType::ParameterMonitoringDefinitionStatusReport};

	[[maybe_unused]] constexpr MessageTypeNum ST13Reports[] = {
	    LargePacketTransferService::MessageType::FirstDownlinkPartReport,
	    LargePacketTransferService::MessageType::InternalDownlinkPartReport,
	    LargePacketTransferService::MessageType::LastDownlinkPartReport};

	[[maybe_unused]] constexpr MessageTypeNum ST14Reports[] = {
	    RealTimeForwardingControlService::MessageType::AppProcessConfigurationContentReport,
	    RealTimeForwardingControlService::MessageType::EventReportConfigurationContentReport};

	[[maybe_unused]] constexpr MessageTypeNum ST15Reports[] = {
	    StorageAndRetrievalService::MessageType::ApplicationProcessReport,
	    StorageAndRetrievalService::MessageType::PacketStoreContentSummaryReport,
	    StorageAndRetrievalService::MessageType::PacketStoresStatusReport,
	    StorageAndRetrievalService::MessageType::PacketStoreConfigurationReport};

	[[maybe_unused]] constexpr MessageTypeNum ST17Reports[] = {
	    TestService::MessageType::AreYouAliveTestReport,
	    TestService::MessageType::OnBoardConnectionTestReport};

	[[maybe_unused]] constexpr MessageTypeNum ST19Reports[] = {
	    EventActionService::MessageType::EventActionStatusReport};

	[[maybe_unused]] constexpr MessageTypeNum ST20Reports[] = {
	    ParameterService::MessageType::ParameterValuesReport};

	[[maybe_unused]] constexpr MessageTypeNum ST23Reports[] = {
	    FileManagementService::MessageType::CreateAttributesReport,
	    FileManagementService::MessageType::FoundFilesReport,
	    FileManagementService::MessageType::SummaryDirectoryReport,
	    FileManagementService::MessageType::FileCopyStatusReport};

	[[maybe_unused]] constexpr MessageTypeNum ST128Reports[] = {
	    DummyService::MessageType::LogString};

	constexpr ServiceReportTypes ReportingServices[] = {
#ifdef SERVICE_REQUESTVERIFICATION
	    {RequestVerificationService::ServiceType, ST01Reports},
#endif
#ifdef SERVICE_HOUSEKEEPING
	    {HousekeepingService::ServiceType, ST03Reports},
#endif
#ifdef SERVICE_PARAMETERSTATISTICS
	    {ParameterStatisticsService::ServiceType, ST04Reports},
#endif
#ifdef SERVICE_EVENTREPORT
	    {EventReportService::ServiceType, ST05Reports},
#endif
#ifdef SERVICE_MEMORY
	    {MemoryManagementService::ServiceType, ST06Reports},
#endif
#ifdef SERVICE_TIMESCHEDULING
	    {TimeBasedSchedulingService::ServiceType, ST11Reports},
#endif
#ifdef SERVICE_ONBOARDMONITORING
	    {OnBoardMonitoringService::ServiceType, ST12Reports},
#endif
#ifdef SERVICE_LARGEPACKET
	    {LargePacketTransferService::ServiceType, ST13Reports},
#endif
#ifdef SERVICE_REALTIMEFORWARDINGCONTROL
	    {RealTimeForwardingControlService::ServiceType, ST14Reports},
#endif
#ifdef SERVICE_STORAGEANDRETRIEVAL
	    {StorageAndRetrievalService::ServiceType, ST15Reports},
#endif
#ifdef SERVICE_TEST
	    {TestService::ServiceType, ST17Reports},
#endif
#ifdef SERVICE_EVENTACTION
	    {EventActionService::ServiceType, ST19Reports},
#endif
#ifdef SERVICE_PARAMETER
	    {ParameterService::ServiceType, ST20Reports},
#endif
#ifdef SERVICE_FILE_MANAGEMENT
	    {FileManagementService::ServiceType, ST23Reports},
#endif
#ifdef SERVICE_DUMMY
	    {DummyService::ServiceType, ST128Reports},
#endif
	};

	/**
	 * @return The largest number of report types that a service in ReportingServices has.
	 */
	constexpr size_t findMaxReportTypesPerService() {
		size_t maxReportTypes = 0;
		for (const auto& service: ReportingServices) {
			maxReportTypes = std::max(maxReportTypes, service.reportTypes.size());
		}
		return maxReportTypes;
	}

	static_assert(std::size(ReportingServices) <= ECSSMaxServiceTypeDefinitions, "Every reporting service has to fit in the service type definitions of an application process");
	static_assert(findMaxReportTypesPerService() <= ECSSMaxReportTypeDefinitions, "A service has more report types than a report type definition can hold");

	constexpr etl::span<const ServiceReportTypes> MessagesOfService(ReportingServices);

	ReportTypes findReportTypes(ServiceTypeNum serviceType) {
		const auto HasServiceType = [serviceType](const ServiceReportTypes& service) {
			return service.serviceType == serviceType;
		};
		const auto* reportingService = etl::find_if(std::begin(ReportingServices), std::end(ReportingServices), HasServiceType);
		if (reportingService == std::end(ReportingServices)) {
			return {};
		}
		return reportingService->reportTypes;
	}

} // namespace AllReportTypes
