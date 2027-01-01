#pragma once

#include <iterator>
#include "Helpers/AppProcessConfiguration.hpp"
#include "Services/EventReportService.hpp"
#include "Services/HousekeepingService.hpp"
#include "etl/span.h"

namespace ForwardingAndPacketHelper {
	/**
	 * N1 = 0 in TC[14,2] and TC[15,4] empties the whole configuration.
	 */
	inline constexpr uint8_t AllApplicationProcesses = 0;

	/**
	 * N2 = 0 covers all report types of the application process.
	 */
	inline constexpr uint8_t AllServiceTypes = 0;

	/**
	 * N3 = 0 covers all report types of the service type.
	 */
	inline constexpr uint8_t AllMessageTypes = 0;

	/**
	 * The first of the service types that no service uses, which fill a configuration up to its limits.
	 */
	inline constexpr ServiceTypeNum FirstUnusedServiceType = 100;

	/**
	 * The first of the message types that no report of these services uses, which fill a service type definition up to
	 * its limit.
	 */
	inline constexpr MessageTypeNum FirstUnusedMessageType = 100;

	static inline ApplicationProcessId applications[] = {ApplicationId};
	static inline ServiceTypeNum services[] = {HousekeepingService::ServiceType, EventReportService::ServiceType};
	static inline ServiceTypeNum allServices[] = {1, 3, 4, 5, 6, 11, 12, 13, 14, 15, 17, 19, 20, 23, 128};
	static inline ServiceTypeNum redundantServices[] = {1, 3, 4, 5, 6, 11, 12, 13, 14, 15, 17, 19, 20, 23, 128, 1, 3};
	static_assert(std::size(allServices) == ECSSMaxServiceTypeDefinitions,
	              "The tests fill an application process up to its service type limit with allServices");
	static inline MessageTypeNum messages1[] = {HousekeepingService::MessageType::HousekeepingPeriodicPropertiesReport,
	                                            HousekeepingService::MessageType::HousekeepingParametersReport};
	static inline MessageTypeNum messages2[] = {EventReportService::MessageType::InformativeEventReport,
	                                            EventReportService::MessageType::DisabledListEventReport};

	/**
	 * The number of report types that a request lists for the service types in services.
	 */
	inline constexpr size_t ReportTypesOfServices = std::size(messages1) + std::size(messages2);

	/**
	 * The application processes that the validInvalid* requests address, in order. The first one hosts the service.
	 * Those requests mix valid and invalid instructions: each test leaves one of the other two uncontrolled, and checks
	 * that only the invalid instructions are rejected.
	 */
	static inline ApplicationProcessId validInvalidApplications[] = {ApplicationId, ApplicationId + 1, ApplicationId + 2};

	void validReportTypes(Message& request);

	void duplicateReportTypes(Message& request);

	/**
	 * Appends a request for validInvalidApplications. The first application process asks for the service types in
	 * redundantServices and the others for services, each with the report types of messagesOfService.
	 */
	void validInvalidReportTypes(Message& request);

	void validAllReportsOfService(Message& request);

	/**
	 * Like validInvalidReportTypes, with the first two application processes asking for all report types of each
	 * service type.
	 */
	void validInvalidAllReportsOfService(Message& request);

	void validAllReportsOfApp(Message& request);

	/**
	 * Check the selected reports for the hosting application against every reporting service.
	 */
	void checkAllReportsOfApp(const ApplicationProcessConfiguration& configuration);

	/**
	 * Appends a request for validInvalidApplications. The first two application processes ask for all their report
	 * types, and the third for the report types of services.
	 */
	void validInvalidAllReportsOfApp(Message& request);

	uint8_t countServicesWithOneReportType();

	/**
	 * The report types that the requests use for the service type at \p serviceIndex of services.
	 */
	etl::span<const MessageTypeNum> messagesOfService(uint8_t serviceIndex);

	/**
	 * Adds empty definitions of unused service types to \p applicationID until it has \p serviceTypes of them.
	 */
	void addUnusedServiceTypes(ApplicationProcessConfiguration& configuration, ApplicationProcessId applicationID,
	                           uint8_t serviceTypes);

	/**
	 * Adds \p count unused message types to \p reportTypes.
	 */
	void addUnusedMessageTypes(ApplicationProcessConfiguration::ReportTypeDefinitions& reportTypes, size_t count);
}
