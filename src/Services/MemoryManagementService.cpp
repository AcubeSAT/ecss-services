#include "ECSS_Configuration.hpp"
#ifdef SERVICE_MEMORY

#include "Services/MemoryManagementService.hpp"
#include <algorithm>
#include <limits>
#ifdef SERVICE_MEMORY_OBJECTS
#include "ServicePool.hpp"
#endif

MemoryManagementService::MemoryManagementService() {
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

#ifdef SERVICE_MEMORY_OBJECTS

MemoryManagementService::StructuredDataMemoryManagement::StructuredDataMemoryManagement(MemoryManagementService& parent)
    : mainService(parent) {}

void MemoryManagementService::StructuredDataMemoryManagement::execute(Message& request) const {
	Filesystem::Path path("");
	if (not request.readOctetString(path) ||
	    not ErrorHandler::assertRequest(path.find('\0') == Filesystem::Path::npos, request, ErrorHandler::ObjectPathIsInvalid) ||
	    not ErrorHandler::assertRequest(request.readPosition + sizeof(InstructionType) <= request.dataSize, request,
	                                    ErrorHandler::MessageTooShort)) {
		return;
	}

	const auto count = request.read<InstructionType>();
	if (not ErrorHandler::assertRequest(count != 0U, request, ErrorHandler::NoInstructionsInRequest)) {
		return;
	}

	const bool load = (request.messageType == LoadObjectMemoryData);
	const size_t instructionSize = load ? DataHeaderSize : AreaInstructionSize;
	if (not ErrorHandler::assertRequest(count <= (request.dataSize - request.readPosition) / instructionSize, request,
	                                    ErrorHandler::MessageTooShort)) {
		return;
	}

	if (load) {
		loadObjectMemoryData(request, path, count);
	} else {
		reportObjectMemoryData(request, path, count);
	}
}

etl::optional<Filesystem::Attributes> MemoryManagementService::StructuredDataMemoryManagement::objectAttributes(
    const Message& request, const Filesystem::Path& path) {
	const auto attributes = Filesystem::getFileAttributes(path);
	if (attributes.has_value()) {
		return attributes.value();
	}

	switch (attributes.error()) {
		case Filesystem::Error::FileDoesNotExist:
			ErrorHandler::reportError(request, ErrorHandler::MemoryObjectDoesNotExist);
			break;
		case Filesystem::Error::PathLeadsToDirectory:
			ErrorHandler::reportError(request, ErrorHandler::ObjectPathIsInvalid);
			break;
		default:
			ErrorHandler::reportError(request, ErrorHandler::UnknownExecutionStartError);
			break;
	}
	return etl::nullopt;
}

etl::optional<MemoryManagementService::StructuredDataMemoryManagement::LoadInstruction>
MemoryManagementService::StructuredDataMemoryManagement::readLoadInstruction(Message& request) {
	if (not ErrorHandler::assertRequest(request.readPosition + DataHeaderSize <= request.dataSize, request,
	                                    ErrorHandler::MessageTooShort)) {
		return etl::nullopt;
	}
	const auto offset = request.read<FileOffset>();
	const auto data = request.readOctetStringView();
	if (not data) {
		return etl::nullopt;
	}
	return LoadInstruction{offset, *data};
}

void MemoryManagementService::StructuredDataMemoryManagement::loadObjectMemoryData(
    Message& request, const Filesystem::Path& path, InstructionType count) const {
	const auto instructionsPosition = request.readPosition;
	size_t minimumFileSize = 0;
	size_t writtenEnd = 0;
	for (InstructionType i = 0; i < count; i++) {
		const auto instruction = readLoadInstruction(request);
		if (not instruction) {
			return;
		}
		const size_t offset = instruction->offset;
		if (instruction->data.size() > std::numeric_limits<size_t>::max() - offset) {
			ErrorHandler::reportError(request, ErrorHandler::InvalidMemoryOffset);
			return;
		}
		if (offset > writtenEnd) {
			minimumFileSize = offset;
		}
		writtenEnd = std::max(writtenEnd, offset + instruction->data.size());
	}

	const auto attributes = objectAttributes(request, path);
	if (not attributes ||
	    not ErrorHandler::assertRequest(not attributes->isLocked, request, ErrorHandler::MemoryObjectIsWriteProtected) ||
	    not ErrorHandler::assertRequest(minimumFileSize <= attributes->sizeInBytes, request,
	                                    ErrorHandler::InvalidMemoryOffset)) {
		return;
	}

#ifdef SERVICE_REQUESTVERIFICATION
	if ((request.acknowledgementFlags & Message::StartOfExecutionFlag) != 0U) {
		Services.requestVerification.successStartExecutionVerification(request);
	}
#endif
	request.resetRead();
	request.skipBytes(instructionsPosition);
	for (InstructionType i = 0; i < count; i++) {
		const auto instruction = readLoadInstruction(request);
		if (not instruction) {
			return;
		}
		const auto result = Filesystem::writeFile(path, instruction->offset, instruction->data);
		if (not result.has_value()) {
			ErrorHandler::reportError(request, ErrorHandler::fileAccessError(result.error(), ErrorHandler::MemoryWriteError));
			return;
		}
	}
#ifdef SERVICE_REQUESTVERIFICATION
	if ((request.acknowledgementFlags & Message::CompletionOfExecutionFlag) != 0U) {
		Services.requestVerification.successCompletionExecutionVerification(request);
	}
#endif
}

void MemoryManagementService::StructuredDataMemoryManagement::reportObjectMemoryData(
    Message& request, const Filesystem::Path& path, InstructionType count) const {
	const auto attributes = objectAttributes(request, path);
	if (not attributes) {
		return;
	}

	const bool dump = request.messageType == DumpObjectMemoryData;
	const size_t headerSize = dump ? DataHeaderSize : AreaInstructionSize + CRCHelper::CRCField;
	Message report = mainService.createTM(dump ? DumpedObjectMemoryDataReport : CheckedObjectMemoryDataReport, request);
	report.appendOctetString(path);
	const auto countPosition = report.dataSize;
	report.append<InstructionType>(0);
	const auto areasStart = report.dataSize;

	InstructionType validInstructions = 0;
	for (InstructionType i = 0; i < count; i++) {
		const auto offset = request.read<FileOffset>();
		const auto length = request.read<FileDataLength>();
		if (not attributes->contains(offset, length)) {
			continue;
		}

		const size_t remaining = report.data.size() - report.dataSize;
		if (remaining < headerSize || (dump && length > remaining - headerSize)) {
			ErrorHandler::reportError(request, ErrorHandler::ObjectsDoNotFitInReport);
			return;
		}

		report.append<FileOffset>(offset);
		if (dump) {
			if (report.reserveOctetString(length).size() != length) {
				return;
			}
		} else {
			report.append<FileDataLength>(length);
			report.append<CRCSize>(0);
		}
		validInstructions++;
	}

	for (InstructionType i = validInstructions; i < count; i++) {
		ErrorHandler::reportError(request, ErrorHandler::InvalidMemoryOffset);
	}
	if (validInstructions == 0U) {
		return;
	}

	report.setHalfword(countPosition, validInstructions);
	report.skipBytes(areasStart);
	while (report.readPosition < report.dataSize) {
		const auto result = fillObjectArea(report, path);
		if (not result.has_value()) {
			ErrorHandler::reportError(request, ErrorHandler::fileAccessError(result.error(), ErrorHandler::MemoryReadError));
			return;
		}
	}
	report.resetRead();
	mainService.handleMessage(report);
}

etl::expected<void, Filesystem::Error> MemoryManagementService::StructuredDataMemoryManagement::fillObjectArea(
    Message& report, const Filesystem::Path& path) {
	const auto offset = report.read<FileOffset>();
	if (report.messageType == DumpedObjectMemoryDataReport) {
		const auto length = report.read<MemoryDataLength>();
		const etl::span<uint8_t> bytes(report.data.data() + report.readPosition, length);
		report.skipBytes(length);
		return Filesystem::readFile(path, offset, bytes);
	}

	const auto length = report.read<FileDataLength>();
	const auto checksum = Filesystem::checksumFile(path, offset, length);
	if (not checksum.has_value()) {
		return etl::unexpected(checksum.error());
	}
	report.setHalfword(report.readPosition, checksum.value());
	report.skipBytes(sizeof(CRCSize));
	return {};
}

#endif

void MemoryManagementService::execute(Message& message) {
	switch (message.messageType) {
		case LoadRawMemoryDataAreas:
			loadRawData(message);
			break;
		case DumpRawMemoryData:
			rawDataMemorySubservice.dumpRawData(message);
			break;
		case CheckRawMemoryData:
			rawDataMemorySubservice.checkRawData(message);
			break;
#ifdef SERVICE_MEMORY_OBJECTS
		case LoadObjectMemoryData:
		case DumpObjectMemoryData:
		case CheckObjectMemoryData:
			if (message.assertTC(ServiceType, message.messageType)) {
				structuredDataMemorySubservice.startRequest(message);
			}
			break;
#endif
		default:
			ErrorHandler::reportInternalError(ErrorHandler::OtherMessageType);
	}
}

#endif
