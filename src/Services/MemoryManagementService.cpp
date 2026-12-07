#include "Services/MemoryManagementService.hpp"
#include <algorithm>

using namespace Filesystem;

MemoryManagementService::MemoryManagementService()
    : rawDataMemorySubservice(*this), structuredDataMemoryManagementSubService(*this) {
	serviceType = MemoryManagementService::ServiceType;
	initializeMemoryVector();
}

MemoryManagementService::RawDataMemoryManagement::RawDataMemoryManagement(MemoryManagementService& parent)
    : mainService(parent) {}

void MemoryManagementService::loadRawData(Message& request) {
	/**
	 * Bear in mind that there is currently no error checking for invalid parameters.
	 * A future version will include error checking and the corresponding error report/notification,
	 * as the manual implies.
	 *
	 * @todo (#255): Add error checking and reporting for the parameters
	 * @todo (#256): Add failure reporting
	 */

	request.assertTC(MemoryManagementService::ServiceType, MemoryManagementService::MessageType::LoadRawMemoryDataAreas);

	MemoryId memoryID = request.read<MemoryId>();

	auto memoryOpt = getMemoryFromId(memoryID);

	if (!memoryOpt.has_value()) {
		// @todo(#257): Send a failed start of execution
		return;
	}

	auto& memory = memoryOpt.value().get();

	etl::array<ReadData, ECSSMaxStringSize> readData = {};

	uint16_t const iterationCount = request.readUint16();

	for (std::size_t j = 0; j < iterationCount; j++) {
		const MemoryAddress memoryAddress = request.read<MemoryAddress>();
		const MemoryDataLength dataLength = request.readOctetString(readData.data()); // NOLINT(cppcoreguidelines-init-variables)
		const MemoryManagementChecksum checksum = request.readBits(BitsInMemoryManagementChecksum);

		if (dataLength > readData.size()) {
			ErrorHandler::reportError(request, ErrorHandler::ExecutionStartErrorType::UnableToHandleMemoryDataLength);
			continue;
		}

		if (!dataValidator(readData.data(), checksum, dataLength)) {
			ErrorHandler::reportError(request, ErrorHandler::ChecksumFailed);
			continue;
		}

		if (!memory.isValidAddress(memoryAddress) ||
		    !memory.isValidAddress(memoryAddress + dataLength)) {
			ErrorHandler::reportError(request, ErrorHandler::AddressOutOfRange);
			continue;
		}

		for (std::size_t i = 0; i < dataLength; i++) {
			memory.writeData(memoryAddress, i, readData[i]);
		}

		for (std::size_t i = 0; i < dataLength; i++) {
			readData[i] = memory.readData(memoryAddress, i);
		}

		if (checksum != CRCHelper::calculateCRC(readData.data(), dataLength)) {
			ErrorHandler::reportError(request, ErrorHandler::ChecksumFailed);
		}
	}
}

void MemoryManagementService::RawDataMemoryManagement::dumpRawData(Message& request) {
	if (!request.assertTC(ServiceType, MessageType::DumpRawMemoryData)) {
		return;
	}

	Message report = mainService.createTM(MemoryManagementService::MessageType::DumpRawMemoryDataReport);

	MemoryId memoryID = request.read<MemoryId>();

	auto memoryOpt = mainService.getMemoryFromId(memoryID);

	if (!memoryOpt.has_value()) {
		// @todo(#257): Send a failed start of execution
		return;
	}

	const auto& memory = memoryOpt.value().get();

	etl::array<ReadData, ECSSMaxStringSize> readData = {};
	uint16_t const iterationCount = request.readUint16();

	report.append<MemoryId>(memoryID);
	report.appendUint16(iterationCount);

	for (std::size_t j = 0; j < iterationCount; j++) {
		const MemoryAddress memoryAddress = request.read<MemoryAddress>();
		const MemoryDataLength readLength = request.read<MemoryDataLength>();

		if (readLength > readData.size()) {
			ErrorHandler::reportError(request, ErrorHandler::ExecutionStartErrorType::UnableToHandleMemoryDataLength);
			continue;
		}
		if (!memory.isValidAddress(memoryAddress) ||
		    !memory.isValidAddress(memoryAddress + readLength)) {
			ErrorHandler::reportError(request, ErrorHandler::AddressOutOfRange);
			continue;
		}

		for (std::size_t i = 0; i < readLength; i++) {
			readData[i] = memory.readData(memoryAddress, i);
		}

		report.append<MemoryAddress>(memoryAddress);
		report.appendOctetString(String<ECSSMaxFixedOctetStringSize>(readData.data(), readLength));
		report.append<CRCSize>(CRCHelper::calculateCRC(readData.data(), readLength));
	}

	mainService.handleMessage(report);
	request.resetRead();
}

void MemoryManagementService::RawDataMemoryManagement::checkRawData(Message& request) {
	if (!request.assertTC(ServiceType, MessageType::CheckRawMemoryData)) {
		return;
	}

	Message report = mainService.createTM(MemoryManagementService::MessageType::CheckRawMemoryDataReport);
	const MemoryId memoryID = request.read<MemoryId>();

	auto memoryOpt = mainService.getMemoryFromId(memoryID);

	if (!memoryOpt.has_value()) {
		// @todo(#257): Send a failed start of execution
		return;
	}

	auto& memory = memoryOpt.value().get();

	etl::array<ReadData, ECSSMaxStringSize> readData = {};
	uint16_t const iterationCount = request.readUint16();

	report.append<MemoryId>(memoryID);
	report.appendUint16(iterationCount);

	for (std::size_t j = 0; j < iterationCount; j++) {
		const MemoryAddress memoryAddress = request.read<MemoryAddress>();
		const MemoryDataLength readLength = request.read<MemoryDataLength>();

		if (readLength > readData.size()) {
			ErrorHandler::reportError(request, ErrorHandler::ExecutionStartErrorType::UnableToHandleMemoryDataLength);
			continue;
		}
		if (!memory.isValidAddress(memoryAddress) ||
		    !memory.isValidAddress(memoryAddress + readLength)) {
			ErrorHandler::reportError(request, ErrorHandler::AddressOutOfRange);
			continue;
		}

		for (std::size_t i = 0; i < readLength; i++) {
			readData[i] = memory.readData(memoryAddress, i);
		}

		report.append<MemoryAddress>(memoryAddress);
		report.append<MemoryDataLength>(readLength);
		report.append<CRCSize>(CRCHelper::calculateCRC(readData.data(), readLength));
	}

	mainService.handleMessage(report);
	request.resetRead();
}

void MemoryManagementService::StructuredDataMemoryManagementSubService::loadObjectMemoryData(Message& request) {
	if (not request.assertTC(ServiceType, LoadObjectMemoryData)) {
		return;
	}

	const Path fullPath = request.readOctetString<FullPathSize>();
	if (not ErrorHandler::assertRequest(request.readPosition + sizeof(InstructionType) <= request.dataSize, request,
	                                    ErrorHandler::MessageTooShort)) {
		return;
	}
	auto numberOfInstructions = request.read<InstructionType>();
	if (numberOfInstructions == 0U) {
		ErrorHandler::reportError(request, ErrorHandler::ExecutionStartErrorType::NoInstructionsInRequest);
		return;
	}

	const auto attributes = getFileAttributes(fullPath);
	if (not attributes.has_value()) {
		ErrorHandler::reportError(request, ErrorHandler::ExecutionStartErrorType::MemoryObjectDoesNotExist);
		return;
	}

	if (attributes.value().isLocked) {
		ErrorHandler::reportError(request, ErrorHandler::ExecutionStartErrorType::MemoryObjectIsWriteProtected);
		return;
	}

	const uint16_t instructionsPosition = request.readPosition;
	if (not checkLoadInstructions(request, numberOfInstructions, attributes.value().sizeInBytes)) {
		return;
	}
	request.resetRead();
	request.skipBytes(instructionsPosition);

	while (numberOfInstructions-- != 0U) {
		const FileOffset offset = request.read<FileOffset>();
		const MemoryDataLength dataLength = request.read<MemoryDataLength>();
		const etl::span<const uint8_t> data(request.data.data() + request.readPosition, dataLength);
		request.skipBytes(dataLength);

		if (not writeFile(fullPath, offset, data).has_value()) {
			ErrorHandler::reportError(request, ErrorHandler::ExecutionCompletionErrorType::MemoryWriteError);
			return;
		}
	}
}

bool MemoryManagementService::StructuredDataMemoryManagementSubService::checkLoadInstructions(
    Message& request, InstructionType numberOfInstructions, size_t objectSize) {
	while (numberOfInstructions-- != 0U) {
		if (not ErrorHandler::assertRequest(request.readPosition + DataHeaderSize <= request.dataSize, request,
		                                    ErrorHandler::MessageTooShort)) {
			return false;
		}
		const FileOffset offset = request.read<FileOffset>();
		const MemoryDataLength dataLength = request.read<MemoryDataLength>();

		if (not ErrorHandler::assertRequest(request.readPosition + dataLength <= request.dataSize, request,
		                                    ErrorHandler::MessageTooShort)) {
			return false;
		}

		if (offset > objectSize) {
			ErrorHandler::reportError(request, ErrorHandler::ExecutionStartErrorType::InvalidMemoryOffset);
			return false;
		}

		request.skipBytes(dataLength);
		objectSize = std::max(objectSize, static_cast<size_t>(offset) + dataLength);
	}
	return true;
}

void MemoryManagementService::StructuredDataMemoryManagementSubService::dumpObjectMemoryData(Message& request) const {
	if (not request.assertTC(ServiceType, DumpObjectMemoryData)) {
		return;
	}
	reportObjectMemoryData(request, DumpedObjectMemoryDataReport);
}

void MemoryManagementService::StructuredDataMemoryManagementSubService::checkObjectMemoryData(Message& request) const {
	if (not request.assertTC(ServiceType, CheckObjectMemoryData)) {
		return;
	}
	reportObjectMemoryData(request, CheckedObjectMemoryDataReport);
}

void MemoryManagementService::StructuredDataMemoryManagementSubService::reportObjectMemoryData(Message& request,
                                                                                               MessageType reportType) const {
	const Path fullPath = request.readOctetString<FullPathSize>();
	if (not ErrorHandler::assertRequest(request.readPosition + sizeof(InstructionType) <= request.dataSize, request,
	                                    ErrorHandler::MessageTooShort)) {
		return;
	}
	auto numberOfInstructions = request.read<InstructionType>();
	if (numberOfInstructions == 0U) {
		ErrorHandler::reportError(request, ErrorHandler::ExecutionStartErrorType::NoInstructionsInRequest);
		return;
	}

	const auto attributes = getFileAttributes(fullPath);
	if (not attributes.has_value()) {
		ErrorHandler::reportError(request, ErrorHandler::ExecutionStartErrorType::MemoryObjectDoesNotExist);
		return;
	}
	const size_t objectSize = attributes.value().sizeInBytes;

	const uint16_t instructionsPosition = request.readPosition;
	const auto validInstructions = countValidInstructions(request, numberOfInstructions, fullPath, objectSize, reportType);
	if (not validInstructions) {
		return;
	}
	request.resetRead();
	request.skipBytes(instructionsPosition);

	Message report = mainService.createTM(reportType);
	report.appendOctetString(fullPath);
	report.append<InstructionType>(validInstructions.value());

	while (numberOfInstructions-- != 0U) {
		const FileOffset offset = request.read<FileOffset>();
		const FileDataLength length = request.read<FileDataLength>();
		if (not isInsideObject(offset, length, objectSize)) {
			ErrorHandler::reportError(request, ErrorHandler::ExecutionStartErrorType::InvalidMemoryOffset);
			continue;
		}

		const bool isAppended = (reportType == DumpedObjectMemoryDataReport)
		                            ? appendDumpedStructuredData(report, fullPath, offset, length)
		                            : appendCheckedStructuredData(report, fullPath, offset, length);
		if (not isAppended) {
			ErrorHandler::reportError(request, ErrorHandler::ExecutionCompletionErrorType::MemoryReadError);
			return;
		}
	}

	mainService.handleMessage(report);
}

etl::optional<InstructionType> MemoryManagementService::StructuredDataMemoryManagementSubService::countValidInstructions(
    Message& request, InstructionType numberOfInstructions, const Path& fullPath, size_t objectSize,
    MessageType reportType) {
	InstructionType validInstructions = 0;
	uint64_t reportSize = sizeof(uint16_t) + fullPath.size() + sizeof(InstructionType);

	while (numberOfInstructions-- != 0U) {
		if (not ErrorHandler::assertRequest(request.readPosition + AreaInstructionSize <= request.dataSize, request,
		                                    ErrorHandler::MessageTooShort)) {
			return {};
		}
		const FileOffset offset = request.read<FileOffset>();
		const FileDataLength length = request.read<FileDataLength>();

		if (isInsideObject(offset, length, objectSize)) {
			validInstructions++;
			reportSize += (reportType == DumpedObjectMemoryDataReport) ? (DataHeaderSize + static_cast<uint64_t>(length))
		                                                             : (AreaInstructionSize + CRCHelper::CRCField);
		}
	}

	if (reportSize >= ECSSMaxMessageSize) {
		ErrorHandler::reportError(request, ErrorHandler::ExecutionStartErrorType::ObjectsDoNotFitInReport);
		return {};
	}
	return validInstructions;
}

bool MemoryManagementService::StructuredDataMemoryManagementSubService::isInsideObject(FileOffset offset,
                                                                                       FileDataLength length,
                                                                                       size_t objectSize) {
	return static_cast<uint64_t>(offset) + length <= objectSize;
}

bool MemoryManagementService::StructuredDataMemoryManagementSubService::appendDumpedStructuredData(
    Message& report, const Path& fullPath, FileOffset offset, FileDataLength readLength) {
	String<ECSSMaxMessageSize> dumpedData("");
	dumpedData.uninitialized_resize(readLength);
	const etl::span<uint8_t> dumpedBytes(reinterpret_cast<uint8_t*>(dumpedData.data()), dumpedData.size());
	if (not readFile(fullPath, offset, dumpedBytes).has_value()) {
		return false;
	}

	report.append<FileOffset>(offset);
	report.appendOctetString(dumpedData);
	return true;
}

bool MemoryManagementService::StructuredDataMemoryManagementSubService::appendCheckedStructuredData(
    Message& report, const Path& fullPath, FileOffset offset, FileDataLength length) {
	CRCHelper::Engine checksum;
	etl::array<uint8_t, ECSSMaxMessageSize> chunk = {};
	FileDataLength checkedLength = 0;
	while (checkedLength < length) {
		const auto chunkLength = static_cast<FileDataLength>(std::min<size_t>(chunk.size(), length - checkedLength));
		const etl::span<uint8_t> chunkData(chunk.data(), chunkLength);
		if (not readFile(fullPath, offset + checkedLength, chunkData).has_value()) {
			return false;
		}
		checksum.add(chunkData.begin(), chunkData.end());
		checkedLength += chunkLength;
	}

	report.append<FileOffset>(offset);
	report.append<FileDataLength>(length);
	report.append<CRCSize>(checksum.value());
	return true;
}

void MemoryManagementService::execute(Message& message) {
	switch (message.messageType) {
		case LoadObjectMemoryData:
			StructuredDataMemoryManagementSubService::loadObjectMemoryData(message);
			break;
		case LoadRawMemoryDataAreas:
			loadRawData(message);
			break;
		case DumpRawMemoryData:
			rawDataMemorySubservice.dumpRawData(message);
			break;
		case CheckRawMemoryData:
			rawDataMemorySubservice.checkRawData(message);
			break;
		case DumpObjectMemoryData:
			structuredDataMemoryManagementSubService.dumpObjectMemoryData(message);
			break;
		case CheckObjectMemoryData:
			structuredDataMemoryManagementSubService.checkObjectMemoryData(message);
			break;
		default:
			ErrorHandler::reportInternalError(ErrorHandler::OtherMessageType);
	}
}
