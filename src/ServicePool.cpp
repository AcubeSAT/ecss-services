#include "ServicePool.hpp"

ServicePool Services = ServicePool(); // NOLINT(cppcoreguidelines-avoid-non-const-global-variables)

void ServicePool::reset() {
	resetInPlace(this);
}

etl::optional<uint16_t> ServicePool::getAndUpdateMessageTypeCounter(ServiceTypeNum serviceType, MessageTypeNum messageType,
                                                                  ApplicationProcessUserId destinationId) {
	const auto type = static_cast<uint16_t>((serviceType << 8U) | messageType);
	const MessageTypeKey key{destinationId, type};
	const auto counter = messageTypeCounter.full() ? messageTypeCounter.find(key) : messageTypeCounter.insert({key, 0}).first;
	if (not ASSERT_INTERNAL(counter != messageTypeCounter.end(), ErrorHandler::MapFull)) {
		return etl::nullopt;
	}

	return counter->second++;
}

uint16_t ServicePool::getAndUpdatePacketSequenceCounter() {
	uint16_t const value = packetSequenceCounter;

	// Increase the value
	if ((++packetSequenceCounter) >= (1U << MaxPacketSequenceCounterBit)) { // The value of the packet sequence counter is <= (2^14 - 1)
		packetSequenceCounter = 0;
	}

	return value;
}
