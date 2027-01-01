#ifndef ECSS_SERVICES_SERVICEPOOL_HPP
#define ECSS_SERVICES_SERVICEPOOL_HPP

#include <etl/flat_map.h>
#include <etl/memory.h>
#include <etl/optional.h>
#include <etl/utility.h>
#include <type_traits>
#include "ECSS_Configuration.hpp"
#include "Service.hpp"
#include "Services/DummyService.hpp"
#include "Services/EventActionService.hpp"
#include "Services/EventReportService.hpp"
#include "Services/FileManagementService.hpp"
#include "Services/FunctionManagementService.hpp"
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

/**
 * Defines a class that contains instances of all Services.
 *
 * All Services should be stored here and should not be instantiated in a different way.
 */
class ServicePool {
	/**
	 * Each destination has its own counter for each service and message type.
	 */
	using MessageTypeKey = etl::pair<ApplicationProcessUserId, uint16_t>;
	etl::flat_map<MessageTypeKey, uint16_t, ECSSTotalMessageTypes> messageTypeCounter;

	/**
	 * Find or insert a counter. Use the pointer before the next insertion into the flat map.
	 */
	uint16_t* findOrCreateCounter(ServiceTypeNum serviceType, MessageTypeNum messageType, ApplicationProcessUserId destinationId);

	/**
	 * A counter for messages that corresponds to the total number of TM packets sent from an APID
	 */
	uint16_t packetSequenceCounter = 0;

	/**
	 * Maximum counter value for the packet sequence counter is 2^14 - 1. In `getAndUpdatePacketSequenceCounter
	 * ()`, the counter is increased by 1 and if it reaches the maximum value, it is reset to 0. There is a comparison
	 * that shifts 1 to the left by 14 bits to compare, and then reset.
	 * For more info, see: ECSS-E-ST-70-41C, Figure 7-6, the CCSDS packet overview
	 */
	inline static const uint8_t MaxPacketSequenceCounterBit = 14U;

	/**
	 * Reconstruct the pool or one of its services in the same storage.
	 */
	template <typename T>
	static void resetInPlace(T* instance) {
		etl::destroy_at(instance);
		etl::construct_at(instance);
	}

public:
#ifdef SERVICE_DUMMY
	DummyService dummyService;
#endif

#ifdef SERVICE_EVENTACTION
	EventActionService eventAction;
#endif

#ifdef SERVICE_EVENTREPORT
	EventReportService eventReport;
#endif

#ifdef SERVICE_FUNCTION
	FunctionManagementService functionManagement;
#endif

#ifdef SERVICE_HOUSEKEEPING
	HousekeepingService housekeeping;
#endif

#ifdef SERVICE_LARGEPACKET
	LargePacketTransferService largePacketTransferService;
#endif

#ifdef SERVICE_MEMORY
	MemoryManagementService memoryManagement;
#endif

#ifdef SERVICE_PARAMETER
	ParameterService parameterManagement;
#endif

#ifdef SERVICE_ONBOARDMONITORING
	OnBoardMonitoringService onBoardMonitoringService;
#endif

#ifdef SERVICE_REALTIMEFORWARDINGCONTROL
	RealTimeForwardingControlService realTimeForwarding;
#endif

#ifdef SERVICE_PARAMETERSTATISTICS
	ParameterStatisticsService parameterStatistics;
#endif

#ifdef SERVICE_REQUESTVERIFICATION
	RequestVerificationService requestVerification;
#endif

#ifdef SERVICE_STORAGEANDRETRIEVAL
	StorageAndRetrievalService storageAndRetrieval;
#endif

#ifdef SERVICE_TEST
	TestService testService;
#endif

#ifdef SERVICE_TIMESCHEDULING
	TimeBasedSchedulingService timeBasedScheduling;
#endif

#ifdef SERVICE_FILE_MANAGEMENT
    FileManagementService fileManagement;
#endif

	/**
	 * Reserve a counter for each enabled report type at destination zero.
	 * Keep these reports available even when replies use all remaining counters.
	 */
	ServicePool();

	/**
	 * Reset all services and telemetry counters in place.
	 */
	void reset();

	/**
	 * Reset one service in place. Preserve the other services and the pool's telemetry counters.
	 * Call only while the service is idle and no other task can access it.
	 *
	 * @param member Service to reset, for example `&ServicePool::eventAction`.
	 */
	template <typename T>
	void resetService(T ServicePool::*member) {
		static_assert(std::is_base_of_v<Service, T>);
		if (member != nullptr) {
			resetInPlace(&(this->*member));
		}
	}

	/**
	 * Reserve a counter without advancing it. Return false if there is no space for a new counter.
	 */
	[[nodiscard]] bool reserveMessageTypeCounter(ServiceTypeNum serviceType, MessageTypeNum messageType,
	                                             ApplicationProcessUserId destinationId);

	/**
	 * Get and increase the "message type counter" for the next message of a type
	 *
	 * The message type counter counts the type of generated messages per destination, according to requirement
	 * 5.4.2.1j. If the value reaches its max, it is wrapped back to 0.
	 *
	 * @param serviceType The service type ID
	 * @param messageType The message type ID
	 * @param destinationId The user that receives the telemetry
	 * @return The counter for the destination, or etl::nullopt if a new counter would exceed capacity.
	 */
	etl::optional<uint16_t> getAndUpdateMessageTypeCounter(ServiceTypeNum serviceType, MessageTypeNum messageType,
	                                                       ApplicationProcessUserId destinationId = 0);

	/**
	 * Get and increase the "packet sequence count" for the next message
	 *
	 * The packet sequence count is incremented each time a packet is released, with a maximum value of 2^14 - 1
	 *
	 * @return The packet sequence count
	 */
	uint16_t getAndUpdatePacketSequenceCounter();
};

/**
 * A global variable that defines the basic pool where services can be fetched from
 */
extern ServicePool Services; // NOLINT(cppcoreguidelines-avoid-non-const-global-variables)

#endif // ECSS_SERVICES_SERVICEPOOL_HPP
