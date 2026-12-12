#include "Helpers/CRCHelper.hpp"

CRCSize CRCHelper::calculateCRC(const etl::span<const uint8_t>& message) {
	Engine checksum;
	checksum.add(message.begin(), message.end());
	return checksum.value();
}

bool CRCHelper::validateCRC(const uint8_t* message, uint32_t length) {
	if (length < CRCField) {
		return false;
	}

	const CRCSize computed = calculateCRC({message, length - CRCField});
	const CRCSize appended = (static_cast<uint16_t>(message[length - CRCField]) << ByteShift) | message[length - 1];
	return computed == appended;
}
