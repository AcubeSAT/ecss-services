#include "Services/MemoryManagementService.hpp"
#include <algorithm>
#include <limits>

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

bool MemoryManagementService::StructuredDataMemoryManagementSubService::readObjectRequest(
    Message& request, ObjectRequest& object) {
	if (not request.readOctetString(object.fullPath) ||
	    not ErrorHandler::assertRequest(request.readPosition + sizeof(InstructionType) <= request.dataSize, request,
	                                    ErrorHandler::MessageTooShort)) {
		return false;
	}

	object.numberOfInstructions = request.read<InstructionType>();
	if (object.numberOfInstructions == 0U) {
		ErrorHandler::reportError(request, ErrorHandler::ExecutionStartErrorType::NoInstructionsInRequest);
		return false;
	}

	const auto attributes = getFileAttributes(object.fullPath);
	if (not attributes.has_value()) {
		switch (attributes.error()) {
			case Error::FileDoesNotExist:
				ErrorHandler::reportError(request, ErrorHandler::MemoryObjectDoesNotExist);
				break;
			case Error::PathLeadsToDirectory:
				ErrorHandler::reportError(request, ErrorHandler::ObjectPathIsInvalid);
				break;
			default:
				ErrorHandler::reportError(request, ErrorHandler::UnknownExecutionStartError);
				break;
		}
		return false;
	}
	object.attributes = attributes.value();
	return true;
}

/**
 * Translate the access error at the service boundary. The file may disappear between validation and execution.
 */
static ErrorHandler::ExecutionCompletionErrorType objectAccessError(
    Error error, ErrorHandler::ExecutionCompletionErrorType operationError) {
	switch (error) {
		case Error::FileDoesNotExist:
			return ErrorHandler::ObjectDoesNotExist;
		case Error::CommunicationFailure:
			return ErrorHandler::FileSystemCommunicationFailure;
		case Error::InsufficientSpace:
			return ErrorHandler::FileSystemInsufficientSpace;
		default:
			return operationError;
	}
}

void MemoryManagementService::StructuredDataMemoryManagementSubService::loadObjectMemoryData(Message& request) {
	ObjectRequest object;
	if (not request.assertTC(ServiceType, LoadObjectMemoryData) || not readObjectRequest(request, object)) {
		return;
	}

	if (object.attributes.isLocked) {
		ErrorHandler::reportError(request, ErrorHandler::ExecutionStartErrorType::MemoryObjectIsWriteProtected);
		return;
	}

	const uint16_t instructionsPosition = request.readPosition;
	if (not checkLoadInstructions(request, object.numberOfInstructions, object.attributes.sizeInBytes)) {
		return;
	}
	request.resetRead();
	request.skipBytes(instructionsPosition);

	for (InstructionType i = 0; i < object.numberOfInstructions; i++) {
		const FileOffset offset = request.read<FileOffset>();
		const MemoryDataLength dataLength = request.read<MemoryDataLength>();
		const etl::span<const uint8_t> data(request.data.data() + request.readPosition, dataLength);
		request.skipBytes(dataLength);

		if (const auto result = writeFile(object.fullPath, offset, data); not result.has_value()) {
			ErrorHandler::reportError(request, objectAccessError(result.error(), ErrorHandler::MemoryWriteError));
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

		if (offset > objectSize || dataLength > std::numeric_limits<size_t>::max() - offset) {
			ErrorHandler::reportError(request, ErrorHandler::ExecutionStartErrorType::InvalidMemoryOffset);
			return false;
		}

		request.skipBytes(dataLength);
		// A later instruction can write into the area that this instruction will append.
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
	ObjectRequest object;
	if (not readObjectRequest(request, object)) {
		return;
	}

	const uint16_t instructionsPosition = request.readPosition;
	const auto validInstructions = countValidInstructions(request, object, reportType);
	if (validInstructions == 0U) {
		return;
	}
	request.resetRead();
	request.skipBytes(instructionsPosition);

	Message report = mainService.createTM(reportType);
	report.appendOctetString(object.fullPath);
	report.append<InstructionType>(validInstructions);

	for (InstructionType i = 0; i < object.numberOfInstructions; i++) {
		const FileOffset offset = request.read<FileOffset>();
		const FileDataLength length = request.read<FileDataLength>();
		if (not object.attributes.contains(offset, length)) {
			continue;
		}

		const auto result = appendObjectArea(report, object.fullPath, offset, length);
		if (not result.has_value()) {
			ErrorHandler::reportError(request, objectAccessError(result.error(), ErrorHandler::MemoryReadError));
			return;
		}
	}

	mainService.handleMessage(report);
}

InstructionType MemoryManagementService::StructuredDataMemoryManagementSubService::countValidInstructions(
    Message& request, const ObjectRequest& object, MessageType reportType) {
	const auto remainingBytes = request.dataSize - request.readPosition;
	if (not ErrorHandler::assertRequest(object.numberOfInstructions <= remainingBytes / AreaInstructionSize, request,
	                                    ErrorHandler::MessageTooShort)) {
		return 0;
	}

	const bool dump = reportType == DumpedObjectMemoryDataReport;
	const uint16_t fixedBytes = dump ? DataHeaderSize : AreaInstructionSize + CRCHelper::CRCField;
	// The report starts with the same base and instruction count fields as the request.
	uint32_t availableReportBytes = ECSSMaxMessageSize - request.readPosition;
	InstructionType validInstructions = 0;

	for (InstructionType i = 0; i < object.numberOfInstructions; i++) {
		const FileOffset offset = request.read<FileOffset>();
		const FileDataLength length = request.read<FileDataLength>();
		if (not object.attributes.contains(offset, length)) {
			continue;
		}

		const FileDataLength dataBytes = dump ? length : 0U;
		if (availableReportBytes < fixedBytes || dataBytes > availableReportBytes - fixedBytes) {
			ErrorHandler::reportError(request, ErrorHandler::ExecutionStartErrorType::ObjectsDoNotFitInReport);
			return 0;
		}
		availableReportBytes -= fixedBytes + dataBytes;
		validInstructions++;
	}

	// Only an accepted request generates failed starts for its invalid instructions (6.6.4.5g and 6.6.4.6g).
	for (InstructionType i = validInstructions; i < object.numberOfInstructions; i++) {
		ErrorHandler::reportError(request, ErrorHandler::ExecutionStartErrorType::InvalidMemoryOffset);
	}
	return validInstructions;
}

etl::expected<void, Filesystem::Error> MemoryManagementService::StructuredDataMemoryManagementSubService::appendObjectArea(
    Message& report, const Path& fullPath, FileOffset offset, FileDataLength length) {
	report.append<FileOffset>(offset);
	if (report.messageType == DumpedObjectMemoryDataReport) {
		const auto bytes = report.reserveOctetString(length);
		if (bytes.size() != length) {
			return etl::unexpected(Error::ReadFailure);
		}
		return readFile(fullPath, offset, bytes);
	}

	const auto checksum = checksumFile(fullPath, offset, length);
	if (not checksum.has_value()) {
		return etl::unexpected(checksum.error());
	}
	report.append<FileDataLength>(length);
	report.append<CRCSize>(checksum.value());
	return {};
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
