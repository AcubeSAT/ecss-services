#include "ServicePool.hpp"
#include "Helpers/AllReportTypes.hpp"

ServicePool Services = ServicePool(); // NOLINT(cppcoreguidelines-avoid-non-const-global-variables)

uint16_t* ServicePool::findOrCreateCounter(ServiceTypeNum serviceType, MessageTypeNum messageType, ApplicationProcessUserId destinationId) {
	const auto type = static_cast<uint16_t>((serviceType << 8U) | messageType);
	const MessageTypeKey key{destinationId, type};
	const auto counter = messageTypeCounter.full() ? messageTypeCounter.find(key) : messageTypeCounter.insert({key, 0}).first;
	return counter == messageTypeCounter.end() ? nullptr : &counter->second;
}

ServicePool::ServicePool() {
	for (const auto& [serviceType, reportTypes]: AllReportTypes::MessagesOfService) {
		for (const auto reportType: reportTypes) {
			const bool Reserved = reserveMessageTypeCounter(serviceType, reportType, 0);
			if (not ASSERT_INTERNAL(Reserved, ErrorHandler::MapFull)) {
				return;
			}
		}
	}
}

void ServicePool::reset() {
	resetInPlace(this);
}

bool ServicePool::reserveMessageTypeCounter(ServiceTypeNum serviceType, MessageTypeNum messageType, ApplicationProcessUserId destinationId) {
	return findOrCreateCounter(serviceType, messageType, destinationId) != nullptr;
}

etl::optional<uint16_t> ServicePool::getAndUpdateMessageTypeCounter(ServiceTypeNum serviceType, MessageTypeNum messageType,
                                                                  ApplicationProcessUserId destinationId) {
	auto* counter = findOrCreateCounter(serviceType, messageType, destinationId);
	if (not ASSERT_INTERNAL(counter != nullptr, ErrorHandler::MapFull)) {
		return etl::nullopt;
	}

	return (*counter)++;
}

uint16_t ServicePool::getAndUpdatePacketSequenceCounter() {
	uint16_t const value = packetSequenceCounter;

	// Increase the value
	if ((++packetSequenceCounter) >= (1U << MaxPacketSequenceCounterBit)) { // The value of the packet sequence counter is <= (2^14 - 1)
		packetSequenceCounter = 0;
	}

	return value;
}
