#pragma once
#include "etl/span.h"
#include "Helpers/TypeDefinitions.hpp"

/**
 * Namespace containing all the report types for every service type.
 * For use in ST[14] and ST[15]
 *
 * @note
 * This deviates from ECSS-E-ST-70-41C on purpose. In ECSS 6.14.3.2.2 and 6.15.4.2.2, the subservice has no knowledge of
 * the existing report types, and an empty list of definitions means that everything is allowed. Here, "add all report
 * types" is expanded to an explicit list from this table, which lists the report-generating services enabled in this
 * build. Those of a subsystem whose reports are controlled from here must be enabled here too.
 */
namespace AllReportTypes {
	/**
	 * The report types defined for a service.
	 */
	using ReportTypes = etl::span<const MessageTypeNum>;

	/**
	 * A report-generating service type and its report types.
	 */
	struct ServiceReportTypes {
		ServiceTypeNum serviceType;
		ReportTypes reportTypes;
	};

	/**
	 * The report-generating services enabled in this build, with their report types. It and findReportTypes() use only
	 * constexpr data because the ST[14] and ST[15] constructors read them during static initialization.
	 */
	extern const etl::span<const ServiceReportTypes> MessagesOfService;

	/**
	 * @return The report types of the service type, or an empty span if MessagesOfService doesn't list it.
	 */
	ReportTypes findReportTypes(ServiceTypeNum serviceType);

} // namespace AllReportTypes
