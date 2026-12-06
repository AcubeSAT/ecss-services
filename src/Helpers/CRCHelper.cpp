#include "Helpers/CRCHelper.hpp"

uint16_t CRCHelper::calculateCRC(const uint8_t* message, uint32_t length) {
	Engine CRCEngine;

    CRCEngine.add(message, message + length);
	
    return CRCEngine.value();
}

bool CRCHelper::validateCRC(const uint8_t* message, uint32_t length) {
    if (length < 2U) {
        return false;
    }

	uint16_t computed = calculateCRC(message, length - CRCField);
    uint16_t appended = (static_cast<uint16_t>(message[length - CRCField]) << ByteShift) | message[length - 1];
	return computed == appended;
}
