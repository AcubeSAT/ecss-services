#pragma once

#include "ECSS_Definitions.hpp"
#include "ErrorHandler.hpp"
#include "etl/flat_map.h"
#include "etl/functional.h"
#include "etl/optional.h"
#include "etl/span.h"
#include "etl/utility.h"
#include "etl/vector.h"

/**
 * The Application Process configuration. It's a map, storing a vector of report type definitions for each
 * pair of (applicationID, serviceType). It contains definitions, which indicate whether a telemetry message, produced
 * by a service, inside an application process (subsystem), should be forwarded to the ground station (ST[14]) or
 * stored into a packet store (ST[15]).
 *
 * @note
 * Functions named `checkXYZ` report errors through the ErrorHandler, as documented per function.
 * Functions named `isXYZ`, `areXYZ` or `countXYZ` are pure queries and never report errors.
 */
class ApplicationProcessConfiguration {
public:
	/**
	 * Vector containing the Report Type definitions. Each definition has its unique name of type uint8. For
	 * example, a Report Type definition could be 'ReportHousekeepingStructures'.
	 */
	using ReportTypeDefinitions = etl::vector<MessageTypeNum, ECSSMaxReportTypeDefinitions>;

	/**
	 * This is the key for the application process configuration map. It contains a pair with the applicationID and
	 * the serviceType.
	 */
	using AppServiceKey = etl::pair<ApplicationProcessId, ServiceTypeNum>;

	/**
	 * Map containing the report type definitions. Each application process has its own ID. The combination of the
	 * application ID and the service type is used as a key to provide access to the list of report type definitions.
	 *
	 * @note
	 * The report type definitions are the message types of each service. For example a message type for the
	 * 'ParameterStatisticsService' (ST04) is 'ParameterStatisticsService::MessageType::ParameterStatisticsReport'. The
	 * Real Time Forwarding Control Service (ST14) uses this map as a lookup table, to identify whether a requested
	 * triplet (app->service->message type) is allowed to be forwarded to the ground station via the corresponding virtual
	 * channel. The requested message type is only forwarded, if the requested application process ID and service type
	 * already exist in the map, and the requested report type is located in the vector of report types, which corresponds
	 * to the appID and service type.
	 *
	 * This will also be used by the StorageAndRetrievalService (ST15) as a look-up table, regarding which TMs are
	 * allowed to be stored.
	 */
	etl::flat_map<AppServiceKey, ReportTypeDefinitions, ECSSMaxApplicationsServicesCombinations> definitions;

	/**
	 * Add the report types from TC[14,1] or TC[15,3] for the controlled application processes.
	 * Start at the application process count in \p request.
	 */
	void addReportTypes(Message& request, const etl::span<const ApplicationProcessId>& controlledApplications);

	/**
	 * Delete the report types from TC[14,2] or TC[15,4].
	 * Start at the application process count in \p request. Clear this configuration if the count is zero.
	 */
	void deleteReportTypes(Message& request);

	/**
	 * Adds all report types of the specified application process definition, to the application process configuration.
	 * Existing definitions of those service types are replaced.
	 */
	void addAllReportsOfApplication(ApplicationProcessId applicationID);

	/**
	 * Replaces the definition of the specified service type with all of its report types, as specified in ECSS
	 * 6.14.3.4.1l and 6.15.4.4.1n. Reports an ElementNotInArray internal error if the service type is unknown to
	 * AllReportTypes, and a MapFull internal error if the configuration has no room for a new definition. Callers check
	 * the service type first.
	 */
	void addAllReportsOfService(ApplicationProcessId applicationID, ServiceTypeNum serviceType);

	/**
	 * Adds the specified message type to the specified application process and service type definition, if it is not
	 * already there. Reports a MaxReportTypesReached error and adds nothing if the definition is full. A message type
	 * that already exists in a definition that is not full is not an error, as specified in ECSS 6.14.3.4.1k and
	 * 6.15.4.4.1m. Reports an ElementNotInArray internal error if the service type is unknown to AllReportTypes, and a
	 * MapFull internal error if the configuration has no room for a new definition. Callers check the service type first.
	 */
	void checkAndAddReport(const Message& request, ApplicationProcessId applicationID, ServiceTypeNum serviceType,
	    MessageTypeNum messageType);

	/**
	 * Counts the number of service types, stored for the specified application process.
	 */
	uint8_t countServicesOfApplication(ApplicationProcessId applicationID) const;

	/**
	 * Counts the number of report types, stored for the specified service type.
	 */
	uint8_t countReportsOfService(ApplicationProcessId applicationID, ServiceTypeNum serviceType) const;

	/**
	 * Performs the necessary error checking/logging for an application process ID of an 'add report types' request.
	 * Also, skips the necessary bytes from the request message, in case of an invalid request.
	 * If the application process is not controlled, it reports a NotControlledApplication error for each of its
	 * instructions.
	 *
	 * @return True: if the application is valid and passes all the necessary error checking.
	 */
	bool checkApplicationOfAppProcessConfigValid(Message& request, ApplicationProcessId applicationID,
	    uint8_t numOfServices, const etl::span<const ApplicationProcessId>& controlledApplications);

	/**
	 * Performs the necessary error checking/logging for a specific service type of an 'add report types' request.
	 * Also, skips the necessary bytes from the request message, in case of an invalid request.
	 * Reports a NonExistentServiceTypeDefinition error if the service type is unknown to AllReportTypes, with one error
	 * for each instruction of the service type.
	 *
	 * @return True: if the service type is valid and passes all the necessary error checking.
	 */
	bool checkServiceCanBeAdded(Message& request, uint8_t numOfMessages, ServiceTypeNum serviceType) const;

	/**
	 * Checks whether the requested application process is present in the application process configuration.
	 * If it is not, it reports a NonExistentApplicationProcess error for each of its instructions and skips them in
	 * the request.
	 *
	 * @return True: if the application process exists in the configuration.
	 */
	bool checkApplicationInConfiguration(Message& request, ApplicationProcessId applicationID,
	    uint8_t numOfServices) const;

	/**
	 * Checks whether the requested service type is present in the application process configuration.
	 * If it is not, it reports a NonExistentServiceTypeDefinition error for each of its instructions and skips them
	 * in the request.
	 *
	 * @return True: if the service type exists in the configuration.
	 */
	bool checkServiceTypeInConfiguration(Message& request, ApplicationProcessId applicationID,
	    ServiceTypeNum serviceType, uint8_t numOfMessages) const;

	/**
	 * Deletes every definition containing the requested application process ID, from the application process
	 * configuration. Reports a NonExistentApplicationProcess error if the application process has no definition.
	 */
	void deleteApplicationProcess(const Message& request, ApplicationProcessId applicationID);

	/**
	 * Deletes the requested service type definition from the application process configuration. The deletion of the
	 * last service type definition of an application process implicitly deletes the application process definition.
	 * Reports a NonExistentServiceTypeDefinition error if the definition doesn't exist.
	 */
	void deleteServiceType(const Message& request, ApplicationProcessId applicationID, ServiceTypeNum serviceType);

	/**
	 * Deletes the requested report type from the application process configuration. If the deletion results in an
	 * empty service type definition, it deletes the corresponding service type definition as well.
	 * Reports a NonExistentReportTypeDefinition error if the report type isn't in the configuration.
	 */
	void deleteReportType(const Message& request, ApplicationProcessId applicationID, ServiceTypeNum serviceType,
	    MessageTypeNum messageType);

	/**
	 * @return true if the specified application process exists in the definitions map, false otherwise.
	 */
	bool isApplicationEnabled(ApplicationProcessId targetAppID) const;

	/**
	 * @return true if the pair of applicationID and serviceType already exists in the definitions map, false otherwise.
	 */
	bool isServiceAdded(ApplicationProcessId applicationID, ServiceTypeNum serviceType) const;

	/**
	 * @return true if the specified report type exists in the definition of the specified application process and
	 * service type, false otherwise.
	 */
	bool isReportTypeAdded(ApplicationProcessId applicationID, ServiceTypeNum serviceType,
	    MessageTypeNum messageType) const;

	/**
	 * Appends the content of the configuration to a TM[14,4] or TM[15,6] report: the number of application processes,
	 * followed by each application process with its service type and report type definitions.
	 */
	void appendContentToReport(Message& report) const;

private:
	/**
	 * @return The report type definitions of the specified service type, after adding an empty one if there is none,
	 * or nothing, with a MapFull internal error, if the configuration has no room for a new one.
	 */
	etl::optional<etl::reference_wrapper<ReportTypeDefinitions>> findOrAddDefinition(ApplicationProcessId applicationID,
	    ServiceTypeNum serviceType);

	/**
	 * Skips the report type definitions of a single service type block inside an 'add/delete report types' request,
	 * and reports an \p errorType error for each of them (ECSS 6.14.3.4.1i, 6.14.3.4.2e, 6.15.4.4.1k and
	 * 6.15.4.4.2g). A block without report types gets one error.
	 */
	static void rejectReportTypes(Message& request, uint8_t numOfMessages,
	    ErrorHandler::ExecutionStartErrorType errorType);

	/**
	 * Skips `numOfServices` whole service type blocks (service type ID, report type count and report type IDs)
	 * inside an 'add/delete report types' request, and reports an \p errorType error for each of their instructions.
	 * An application process without service type blocks gets one error.
	 */
	static void rejectServiceBlocks(Message& request, uint8_t numOfServices,
	    ErrorHandler::ExecutionStartErrorType errorType);
};
