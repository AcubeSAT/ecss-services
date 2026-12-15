#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <limits>
#include <string>
#include <string_view>
#include <vector>
#include <Message.hpp>
#include <Services/MemoryManagementService.hpp>
#include <catch2/catch_all.hpp>
#include "Helpers/CRCHelper.hpp"
#include "Platform/x86/Helpers/TestMemory.hpp"
#include "ServiceTests.hpp"

using namespace Filesystem;

constexpr MemoryId TEST_MEMORY = 0;

MemoryManagementService& memMangService = Services.memoryManagement;
namespace fs = std::filesystem;

extern TestMemory testMemory;

TEST_CASE("TC[6,2]", "[service][st06]") {
	// Required test variables
	auto arr = testMemory.getDummyArea();
	arr[0] = 'T';
	arr[1] = 'G';
	arr[2] = '\0';
	uint8_t data[2] = {'h', 'R'};

	Message receivedPacket = Message(MemoryManagementService::ServiceType, MemoryManagementService::MessageType::LoadRawMemoryDataAreas, Message::TC, 1);
	receivedPacket.append<MemoryId>(TEST_MEMORY);                              // Memory ID
	receivedPacket.appendUint16(2);                                            // Iteration count
	receivedPacket.append<MemoryAddress>(0); // Start address
	receivedPacket.appendOctetString(String<2>(data));
	receivedPacket.appendBits(16, CRCHelper::calculateCRC(data, 2));               // Append CRC
	receivedPacket.append<MemoryAddress>(2); // Start address
	receivedPacket.appendOctetString(String<1>(data));                             // Append CRC
	receivedPacket.appendBits(16, CRCHelper::calculateCRC(data, 1));
	MessageParser::execute(receivedPacket);

	CHECK(arr[0] == 'h');
	CHECK(arr[1] == 'R');
	CHECK(arr[2] == 'h');
}

TEST_CASE("TC[6,5]", "[service][st06]") {

	auto dummyPointer = testMemory.getDummyArea().data();

	uint8_t stringLocations[] = { 0, 10, 20 };
	uint8_t testString_1[6] = u8"FStrT";
	uint8_t testString_2[8] = u8"SecStrT";
	uint8_t testString_3[2] = {5, 8};

	std::copy(testString_1, testString_1 + sizeof(testString_1), dummyPointer + stringLocations[0]);
	std::copy(testString_2, testString_2 + sizeof(testString_2), dummyPointer + stringLocations[1]);
	std::copy(testString_3, testString_3 + sizeof(testString_3), dummyPointer + stringLocations[2]);

	uint8_t checkString[ECSSMaxStringSize];
	uint16_t readSize = 0, checksum = 0;

	std::copy(testString_1, testString_1 + sizeof(testString_1), dummyPointer + stringLocations[0]);
	std::copy(testString_2, testString_2 + sizeof(testString_2), dummyPointer + stringLocations[1]);

	Message receivedPacket = Message(MemoryManagementService::ServiceType, MemoryManagementService::MessageType::DumpRawMemoryData, Message::TC, 1);
	receivedPacket.append<MemoryId>(TEST_MEMORY);                                            // Memory ID
	receivedPacket.appendUint16(3);                                                          // Iteration count (Equal to 3 test strings)
    receivedPacket.append<MemoryAddress>(stringLocations[0]);       // Start address
	receivedPacket.append<MemoryDataLength>(sizeof(testString_1)); // Data read length

	receivedPacket.append<MemoryAddress>(stringLocations[1]);
	receivedPacket.append<MemoryDataLength>(sizeof(testString_2)); // Data read length

	receivedPacket.append<MemoryAddress>(stringLocations[2]);
	receivedPacket.append<MemoryDataLength>(sizeof(testString_3)); // Data read length
	MessageParser::execute(receivedPacket);
	REQUIRE(ServiceTests::hasOneMessage());

	Message response = ServiceTests::get(0);
	CHECK(response.serviceType == MemoryManagementService::ServiceType);
	CHECK(response.messageType == MemoryManagementService::MessageType::DumpRawMemoryDataReport);
	REQUIRE(response.dataSize ==
	        sizeof(MemoryId) +
	        sizeof(uint16_t) + // iteration count size
			(sizeof(MemoryAddress) + sizeof(testString_1)/sizeof(testString_1[0]) + sizeof(uint16_t) + sizeof(uint16_t)) + // iteration 1
			(sizeof(MemoryAddress) + sizeof(testString_2)/sizeof(testString_2[0]) + sizeof(uint16_t) + sizeof(uint16_t)) + // iteration 2
			(sizeof(MemoryAddress) + sizeof(testString_3)/sizeof(testString_3[0]) + sizeof(uint16_t) + sizeof(uint16_t)) // iteration 3
	        );

	CHECK(response.read<MemoryId>() == TEST_MEMORY);
	CHECK(response.readUint16() == 3);
	CHECK(response.read<MemoryAddress>() == stringLocations[0]);
	readSize = response.readOctetString(checkString);
	checksum = response.readBits(8 * sizeof(MemoryManagementChecksum));
	CHECK(readSize == sizeof(testString_1) / sizeof(testString_1[0]));
	CHECK(checkString[0] == 'F');
	CHECK(checkString[1] == 'S');
	CHECK(checkString[2] == 't');
	CHECK(checkString[3] == 'r');
	CHECK(checkString[4] == 'T');
	CHECK(checkString[5] == '\0');
	CHECK(checksum == CRCHelper::calculateCRC(checkString, readSize));

	CHECK(response.read<MemoryAddress>() == stringLocations[1]);
	readSize = response.readOctetString(checkString);
	checksum = response.readBits(8 * sizeof(MemoryManagementChecksum));
	CHECK(readSize == sizeof(testString_2) / sizeof(testString_2[0]));
	CHECK(checkString[0] == 'S');
	CHECK(checkString[1] == 'e');
	CHECK(checkString[2] == 'c');
	CHECK(checkString[3] == 'S');
	CHECK(checkString[4] == 't');
	CHECK(checkString[5] == 'r');
	CHECK(checkString[6] == 'T');
	CHECK(checkString[7] == '\0');
	CHECK(checksum == CRCHelper::calculateCRC(checkString, readSize));

	CHECK(response.read<MemoryAddress>() == stringLocations[2]);
	readSize = response.readOctetString(checkString);
	checksum = response.readBits(8 * sizeof(MemoryManagementChecksum));
	CHECK(readSize == sizeof(testString_3) / sizeof(testString_3[0]));
	CHECK(checkString[0] == 5);
	CHECK(checkString[1] == 8);
	CHECK(checksum == CRCHelper::calculateCRC(checkString, readSize));
}

TEST_CASE("TC[6,5] rejects a dump longer than the transfer buffer", "[service][st06]") {
	ServiceTests::reset();

	Message receivedPacket = Message(MemoryManagementService::ServiceType, MemoryManagementService::MessageType::DumpRawMemoryData, Message::TC, 1);
	receivedPacket.append<MemoryId>(TEST_MEMORY);
	receivedPacket.appendUint16(1);
	receivedPacket.append<MemoryAddress>(0);
	receivedPacket.append<MemoryDataLength>(5000);

	MessageParser::execute(receivedPacket);

	CHECK(ServiceTests::countThrownErrors(ErrorHandler::ExecutionStartErrorType::UnableToHandleMemoryDataLength) == 1);

	ServiceTests::reset();
}

TEST_CASE("TC[6,2] rejects a load longer than the transfer buffer", "[service][st06]") {
	ServiceTests::reset();

	Message receivedPacket = Message(MemoryManagementService::ServiceType, MemoryManagementService::MessageType::LoadRawMemoryDataAreas, Message::TC, 1);
	receivedPacket.append<MemoryId>(TEST_MEMORY);
	receivedPacket.appendUint16(1);
	receivedPacket.append<MemoryAddress>(0);
	receivedPacket.appendUint16(5000);
	receivedPacket.appendBits(16, 0);

	MessageParser::execute(receivedPacket);

	CHECK(ServiceTests::countThrownErrors(ErrorHandler::ExecutionStartErrorType::UnableToHandleMemoryDataLength) == 1);

	ServiceTests::reset();
}

TEST_CASE("TC[6,9] rejects a check longer than the transfer buffer", "[service][st06]") {
	ServiceTests::reset();

	Message receivedPacket = Message(MemoryManagementService::ServiceType, MemoryManagementService::MessageType::CheckRawMemoryData, Message::TC, 1);
	receivedPacket.append<MemoryId>(TEST_MEMORY);
	receivedPacket.appendUint16(1);
	receivedPacket.append<MemoryAddress>(0);
	receivedPacket.append<MemoryDataLength>(5000);

	MessageParser::execute(receivedPacket);

	CHECK(ServiceTests::countThrownErrors(ErrorHandler::ExecutionStartErrorType::UnableToHandleMemoryDataLength) == 1);

	ServiceTests::reset();
}

TEST_CASE("TC[6,9]", "[service][st06]") {

	auto dummyPointer = testMemory.getDummyArea().data();
	uint8_t stringLocations[] = { 0, 10 };
	uint8_t testString_1[6] = u8"FStrT";
	uint8_t testString_2[8] = u8"SecStrT";

	std::copy(testString_1, testString_1 + sizeof(testString_1), dummyPointer + stringLocations[0]);
	std::copy(testString_2, testString_2 + sizeof(testString_2), dummyPointer + stringLocations[1]);

	uint16_t readSize = 0, checksum = 0;

	Message receivedPacket = Message(MemoryManagementService::ServiceType, MemoryManagementService::MessageType::CheckRawMemoryData, Message::TC, 1);
	receivedPacket.append<MemoryId>(TEST_MEMORY);                                            // Memory ID
	receivedPacket.appendUint16(2);                                                          // Iteration count
	receivedPacket.append<MemoryAddress>(stringLocations[0]);       // Start address
	receivedPacket.append<MemoryDataLength>(sizeof(testString_1) / sizeof(testString_1[0])); // Data read length

	receivedPacket.append<MemoryAddress>(stringLocations[1]);
	receivedPacket.append<MemoryDataLength>(sizeof(testString_2) / sizeof(testString_2[0]));
	MessageParser::execute(receivedPacket);
	REQUIRE(ServiceTests::hasOneMessage());

	Message response = ServiceTests::get(0);
	CHECK(response.serviceType == MemoryManagementService::ServiceType);
	CHECK(response.messageType == MemoryManagementService::MessageType::CheckRawMemoryDataReport);
	REQUIRE(response.dataSize ==
	        sizeof(MemoryId) +
	        sizeof(uint16_t) + // iteration count size
	        2 * (sizeof(MemoryAddress) + sizeof(uint16_t) + sizeof(uint16_t)) // two iterations
	        );

	CHECK(response.read<MemoryId>() == TEST_MEMORY);
	CHECK(response.readUint16() == 2);
	CHECK(response.read<MemoryAddress>() == stringLocations[0]);
	readSize = response.readUint16();
	checksum = response.readBits(8 * sizeof(MemoryManagementChecksum));
	CHECK(readSize == sizeof(testString_1) / sizeof(testString_1[0]));
	CHECK(checksum == CRCHelper::calculateCRC(testString_1, readSize));

	CHECK(response.read<MemoryAddress>() == stringLocations[1]);
	readSize = response.readUint16();
	checksum = response.readBits(8 * sizeof(MemoryManagementChecksum));
	CHECK(readSize == sizeof(testString_2) / sizeof(testString_2[0]));
	CHECK(checksum == CRCHelper::calculateCRC(testString_2, readSize));
}


constexpr const char* ObjectDirectory = "st06";

constexpr const char* MemoryObjectHostPath = "st06/data";

const Path MemoryObjectPath = ServiceTests::toFullPath(MemoryObjectHostPath);

const Path MissingObjectPath = ServiceTests::toFullPath("st06/missing");

const Path DirectoryPath = ServiceTests::toFullPath(ObjectDirectory);

constexpr std::string_view InitialObjectContents = "0123456789";

constexpr std::string_view LoadedData = "abc";

constexpr char Filler = 'a';

constexpr size_t MoreThanAString = 2 * ECSSMaxStringSize;

constexpr size_t MoreThanAMessage = 2 * ECSSMaxMessageSize;

constexpr FileOffset StartOfObject = 0;
constexpr FileOffset BytesPastTheEnd = 1;
constexpr MemoryDataLength OneByte = 1;

constexpr InstructionType NoInstructions = 0;
constexpr InstructionType OneInstruction = 1;
constexpr InstructionType TwoInstructions = 2;
constexpr InstructionType ThreeInstructions = 3;

const size_t ReportHeaderSize = sizeof(uint16_t) + MemoryObjectPath.size() + sizeof(InstructionType);

static void writeObject(std::string_view contents) {
	std::ofstream file(MemoryObjectHostPath, std::ios::binary);
	file.write(contents.data(), static_cast<std::streamsize>(contents.size()));
	file.close();
	REQUIRE(file.good());
}

static void initializeObject() {
	fs::create_directory(ObjectDirectory);
	writeObject(InitialObjectContents);
}

static std::string binaryContents(size_t size) {
	std::string contents(size, '\0');
	contents.front() = 'A';
	contents[size / 2] = '\xFF';
	contents.back() = 'Z';
	return contents;
}

static std::string readObject() {
	std::ifstream file(MemoryObjectHostPath, std::ios::binary);
	REQUIRE(file.is_open());
	return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}

static Message createObjectRequest(MemoryManagementService::MessageType messageType, const Path& base,
                                   InstructionType numberOfInstructions) {
	Message request(MemoryManagementService::ServiceType, messageType, Message::TC, ApplicationId);
	request.appendOctetString(base);
	request.append<InstructionType>(numberOfInstructions);
	return request;
}

static void appendLoadInstruction(Message& request, FileOffset offset, std::string_view data) {
	request.append<FileOffset>(offset);
	const auto bytes = request.reserveOctetString(data.size());
	REQUIRE(bytes.size() == data.size());
	std::copy(data.begin(), data.end(), bytes.begin());
}

static void appendAreaInstruction(Message& request, FileOffset offset, FileDataLength length) {
	request.append<FileOffset>(offset);
	request.append<FileDataLength>(length);
}

template <typename ErrorType>
static void checkObjectFailure(ErrorType error, RequestVerificationService::MessageType type,
                               size_t messageCount = 1, size_t index = 0) {
	CHECK(ServiceTests::thrownError(error));
	REQUIRE(ServiceTests::count() == messageCount);
	CHECK(ServiceTests::isFailureReport(ServiceTests::get(index), type, error));
}

struct ExpectedArea {
	FileOffset offset;
	std::string_view data;
};

static void checkObjectReport(MemoryManagementService::MessageType type, const std::vector<ExpectedArea>& areas,
                              size_t index = 0) {
	REQUIRE(ServiceTests::count() == index + 1);
	Message report = ServiceTests::get(index);
	CHECK(report.serviceType == MemoryManagementService::ServiceType);
	CHECK(report.messageType == type);
	Path path("");
	REQUIRE(report.readOctetString(path));
	CHECK(path == MemoryObjectPath);
	REQUIRE(report.read<InstructionType>() == areas.size());
	for (const auto& area : areas) {
		CHECK(report.read<FileOffset>() == area.offset);
		if (type == MemoryManagementService::DumpedObjectMemoryDataReport) {
			const auto bytes = report.readOctetStringView();
			REQUIRE(bytes.has_value());
			CHECK(std::string_view(reinterpret_cast<const char*>(bytes->data()), bytes->size()) == area.data);
		} else {
			const auto* bytes = reinterpret_cast<const uint8_t*>(area.data.data());
			CHECK(report.read<FileDataLength>() == area.data.size());
			CHECK(report.read<CRCSize>() == CRCHelper::calculateCRC({bytes, area.data.size()}));
		}
	}
	CHECK(report.readPosition == report.dataSize);
}

TEST_CASE("File ranges use the complete file size", "[service][st06]") {
	constexpr FileOffset LastOffset = std::numeric_limits<FileOffset>::max();
	Attributes attributes{LastOffset, false};
	CHECK(attributes.contains(LastOffset - OneByte, OneByte));
	CHECK_FALSE(attributes.contains(LastOffset, OneByte));
	CHECK_FALSE(attributes.contains(LastOffset, LastOffset));

	attributes.sizeInBytes++;
	CHECK(attributes.contains(LastOffset, OneByte));
	CHECK_FALSE(attributes.contains(LastOffset, OneByte + BytesPastTheEnd));
}

TEST_CASE("Reject telemetry before reading an object path", "[service][st06]") {
	Message report(MemoryManagementService::ServiceType, MemoryManagementService::LoadObjectMemoryData, Message::TM);
	Services.memoryManagement.structuredDataMemorySubservice.execute(report);
	CHECK(ServiceTests::thrownError(ErrorHandler::OtherMessageType));
	CHECK(ServiceTests::countErrors() == 1);
	CHECK(ServiceTests::count() == 0);
}

TEST_CASE("Reject an invalid object path before accessing the file", "[service][st06]") {
	const auto type = GENERATE(MemoryManagementService::LoadObjectMemoryData, MemoryManagementService::DumpObjectMemoryData,
	                           MemoryManagementService::CheckObjectMemoryData);
	Message request(MemoryManagementService::ServiceType, type, Message::TC, ApplicationId);
	SECTION("The path length is missing") {
		MessageParser::execute(request);
		checkObjectFailure(ErrorHandler::MessageTooShort, RequestVerificationService::FailedAcceptanceReport);
	}

	SECTION("The path is truncated") {
		request.appendUint16(MemoryObjectPath.size());
		request.appendUint8('/');
		MessageParser::execute(request);
		checkObjectFailure(ErrorHandler::MessageTooShort, RequestVerificationService::FailedAcceptanceReport);
	}

	SECTION("Reject a null byte in an object path") {
		request.appendUint16(3);
		request.appendUint8('a');
		request.appendUint8(0);
		request.appendUint8('b');
		request.append<InstructionType>(OneInstruction);
		MessageParser::execute(request);
		checkObjectFailure(ErrorHandler::ObjectPathIsInvalid, RequestVerificationService::FailedStartOfExecution);
	}

	SECTION("The path exceeds the filesystem limit") {
		request.appendUint16(FullPathSize + OneByte);
		for (size_t i = 0; i <= FullPathSize; i++) {
			request.appendUint8('x');
		}
		request.append<InstructionType>(OneInstruction);
		MessageParser::execute(request);
		checkObjectFailure(ErrorHandler::PathTooLong, RequestVerificationService::FailedAcceptanceReport);
	}
}

TEST_CASE("Reject a truncated object request before looking up its file", "[service][st06]") {
	const auto type = GENERATE(MemoryManagementService::LoadObjectMemoryData, MemoryManagementService::DumpObjectMemoryData,
	                           MemoryManagementService::CheckObjectMemoryData);
	Message request = createObjectRequest(type, MissingObjectPath, OneInstruction);
	request.sourceId = 0x1234;
	MessageParser::execute(request);

	checkObjectFailure(ErrorHandler::MessageTooShort, RequestVerificationService::FailedAcceptanceReport);
	CHECK(ServiceTests::get(0).destinationId == request.sourceId);
}

TEST_CASE("Address object data reports to the requester", "[service][st06]") {
	initializeObject();
	const auto type = GENERATE(MemoryManagementService::DumpObjectMemoryData, MemoryManagementService::CheckObjectMemoryData);
	Message request = createObjectRequest(type, MemoryObjectPath, OneInstruction);
	request.sourceId = 0x1234;
	appendAreaInstruction(request, StartOfObject, OneByte);
	MessageParser::execute(request);

	REQUIRE(ServiceTests::hasOneMessage());
	CHECK(ServiceTests::get(0).serviceType == MemoryManagementService::ServiceType);
	CHECK(ServiceTests::get(0).destinationId == request.sourceId);
	fs::remove_all(ObjectDirectory);
}

TEST_CASE("Do not release an object report without a destination counter", "[service][st06]") {
	initializeObject();
	for (ApplicationProcessUserId destination = 0; destination < ECSSTotalMessageTypes; destination++) {
		const auto counter = Services.getAndUpdateMessageTypeCounter(
		    MemoryManagementService::ServiceType, MemoryManagementService::DumpedObjectMemoryDataReport, destination);
		REQUIRE(counter.has_value());
		CHECK(*counter == 0);
	}

	Message request = createObjectRequest(MemoryManagementService::DumpObjectMemoryData, MemoryObjectPath, OneInstruction);
	request.sourceId = ECSSTotalMessageTypes;
	appendAreaInstruction(request, StartOfObject, OneByte);
	MessageParser::execute(request);
	CHECK(ServiceTests::thrownError(ErrorHandler::MapFull));
	CHECK(ServiceTests::countErrors() == 1);
	CHECK(ServiceTests::count() == 0);

	request.resetRead();
	request.sourceId = 0;
	MessageParser::execute(request);
	REQUIRE(ServiceTests::hasOneMessage());
	CHECK(ServiceTests::get(0).messageTypeCounter == 1);
	CHECK(ServiceTests::get(0).packetSequenceCount == 0);
	fs::remove_all(ObjectDirectory);
}

TEST_CASE("Report each invalid object area without sending an empty report", "[service][st06]") {
	initializeObject();
	const auto type = GENERATE(MemoryManagementService::DumpObjectMemoryData, MemoryManagementService::CheckObjectMemoryData);
	Message request = createObjectRequest(type, MemoryObjectPath, TwoInstructions);
	appendAreaInstruction(request, InitialObjectContents.size(), OneByte);
	appendAreaInstruction(request, std::numeric_limits<FileOffset>::max(), OneByte);
	MessageParser::execute(request);

	CHECK(ServiceTests::countThrownErrors(ErrorHandler::InvalidMemoryOffset) == TwoInstructions);
	for (size_t i = 0; i < TwoInstructions; i++) {
		checkObjectFailure(ErrorHandler::InvalidMemoryOffset, RequestVerificationService::FailedStartOfExecution,
		                   TwoInstructions, i);
	}
	fs::remove_all(ObjectDirectory);
}

TEST_CASE("Report invalid offsets before a file read failure", "[service][st06]") {
	initializeObject();
	fs::permissions(MemoryObjectHostPath, fs::perms::owner_write);
	const auto type = GENERATE(MemoryManagementService::DumpObjectMemoryData, MemoryManagementService::CheckObjectMemoryData);
	Message request = createObjectRequest(type, MemoryObjectPath, TwoInstructions);
	appendAreaInstruction(request, StartOfObject, OneByte);
	appendAreaInstruction(request, InitialObjectContents.size(), OneByte);
	MessageParser::execute(request);

	checkObjectFailure(ErrorHandler::InvalidMemoryOffset, RequestVerificationService::FailedStartOfExecution, 2);
	checkObjectFailure(ErrorHandler::MemoryReadError, RequestVerificationService::FailedCompletionOfExecution, 2, 1);
	fs::remove_all(ObjectDirectory);
}

TEST_CASE("TC[6,1] reports the requested execution stages", "[service][st06]") {
	initializeObject();
	const bool start = GENERATE(false, true);
	const bool completion = GENERATE(false, true);
	Message request = createObjectRequest(MemoryManagementService::LoadObjectMemoryData, MemoryObjectPath, OneInstruction);
	request.sourceId = 0x1234;
	request.acknowledgementFlags = (start ? 0x04U : 0U) | (completion ? 0x01U : 0U);
	appendLoadInstruction(request, StartOfObject, LoadedData);
	MessageParser::execute(request);

	REQUIRE(ServiceTests::count() == static_cast<size_t>(start) + static_cast<size_t>(completion));
	if (start) {
		CHECK(ServiceTests::get(0).messageType == RequestVerificationService::SuccessfulStartOfExecution);
	}
	if (completion) {
		CHECK(ServiceTests::get(start ? 1 : 0).messageType == RequestVerificationService::SuccessfulCompletionOfExecution);
	}
	for (size_t i = 0; i < ServiceTests::count(); i++) {
		CHECK(ServiceTests::isVerificationReportOf(ServiceTests::get(i), request));
		CHECK(ServiceTests::get(i).destinationId == request.sourceId);
	}
	CHECK(readObject() == "abc3456789");
	fs::remove_all(ObjectDirectory);
}

TEST_CASE("TC[6,1] Load Object Memory Data", "[service][st06]") {
	initializeObject();

	SECTION("Load data inside the object") {
		constexpr FileOffset Offset = 2;

		Message request = createObjectRequest(MemoryManagementService::LoadObjectMemoryData, MemoryObjectPath, OneInstruction);
		appendLoadInstruction(request, Offset, LoadedData);
		MessageParser::execute(request);

		CHECK(ServiceTests::hasNoErrors());
		CHECK(ServiceTests::count() == 0);
		CHECK(readObject() == "01abc56789");
	}

	SECTION("Append twice in one request") {
		constexpr std::string_view SecondData = "XYZ";
		constexpr FileOffset FirstOffset = InitialObjectContents.size();
		constexpr FileOffset SecondOffset = FirstOffset + LoadedData.size();

		Message request = createObjectRequest(MemoryManagementService::LoadObjectMemoryData, MemoryObjectPath, TwoInstructions);
		appendLoadInstruction(request, FirstOffset, LoadedData);
		appendLoadInstruction(request, SecondOffset, SecondData);
		MessageParser::execute(request);

		CHECK(ServiceTests::hasNoErrors());
		CHECK(readObject() == "0123456789abcXYZ");
	}

	SECTION("Overwrite part of an earlier append in the same request") {
		constexpr FileOffset End = InitialObjectContents.size();
		Message request = createObjectRequest(MemoryManagementService::LoadObjectMemoryData, MemoryObjectPath, TwoInstructions);
		appendLoadInstruction(request, End, LoadedData);
		appendLoadInstruction(request, End + OneByte, "XYZ");
		MessageParser::execute(request);

		CHECK(ServiceTests::hasNoErrors());
		CHECK(readObject() == "0123456789aXYZ");
	}

	SECTION("Load binary data longer than ECSSMaxStringSize without truncation") {
		const auto data = binaryContents(MoreThanAString);

		Message request = createObjectRequest(MemoryManagementService::LoadObjectMemoryData, MemoryObjectPath, OneInstruction);
		appendLoadInstruction(request, StartOfObject, data);
		MessageParser::execute(request);

		CHECK(ServiceTests::hasNoErrors());
		CHECK(readObject() == data);
	}

	SECTION("Reject a short payload even if the file does not exist") {
		Message request = createObjectRequest(MemoryManagementService::LoadObjectMemoryData, MissingObjectPath, OneInstruction);
		request.append<FileOffset>(StartOfObject);
		request.append<MemoryDataLength>(OneByte);
		MessageParser::execute(request);

		checkObjectFailure(ErrorHandler::MessageTooShort, RequestVerificationService::FailedAcceptanceReport);
	}

	SECTION("A later write cannot bridge a gap left by an earlier instruction") {
		Message request = createObjectRequest(MemoryManagementService::LoadObjectMemoryData, MemoryObjectPath, ThreeInstructions);
		appendLoadInstruction(request, StartOfObject, LoadedData);
		appendLoadInstruction(request, InitialObjectContents.size() + OneByte, LoadedData);
		appendLoadInstruction(request, InitialObjectContents.size(), LoadedData);
		request.acknowledgementFlags = 0x05;
		MessageParser::execute(request);

		checkObjectFailure(ErrorHandler::InvalidMemoryOffset, RequestVerificationService::FailedStartOfExecution);
		CHECK(readObject().compare(InitialObjectContents) == 0);
	}

	SECTION("Reject data that is shorter than its length") {
		constexpr MemoryDataLength MissingBytes = 1;

		Message request = createObjectRequest(MemoryManagementService::LoadObjectMemoryData, MemoryObjectPath, OneInstruction);
		appendLoadInstruction(request, StartOfObject, LoadedData);
		request.dataSize -= MissingBytes;
		MessageParser::execute(request);

		checkObjectFailure(ErrorHandler::MessageTooShort, RequestVerificationService::FailedAcceptanceReport);
		CHECK(ServiceTests::countErrors() == 1);
		CHECK(readObject().compare(InitialObjectContents) == 0);
	}

	SECTION("Reject a request that ends before N") {
		Message request(MemoryManagementService::ServiceType, MemoryManagementService::LoadObjectMemoryData, Message::TC,
		                ApplicationId);
		request.appendOctetString(MemoryObjectPath);
		MessageParser::execute(request);

		checkObjectFailure(ErrorHandler::MessageTooShort, RequestVerificationService::FailedAcceptanceReport);
	}

	SECTION("Reject a request that declares two instructions but supplies only one") {
		Message request = createObjectRequest(MemoryManagementService::LoadObjectMemoryData, MemoryObjectPath, TwoInstructions);
		const auto contents = GENERATE(LoadedData, InitialObjectContents);
		appendLoadInstruction(request, StartOfObject, contents);
		MessageParser::execute(request);

		checkObjectFailure(ErrorHandler::MessageTooShort, RequestVerificationService::FailedAcceptanceReport);
		CHECK(ServiceTests::countErrors() == 1);
		CHECK(readObject().compare(InitialObjectContents) == 0);
	}

	SECTION("An instruction that starts past the end rejects the whole request") {
		constexpr FileOffset OffsetPastTheEnd = InitialObjectContents.size() + BytesPastTheEnd;

		Message request = createObjectRequest(MemoryManagementService::LoadObjectMemoryData, MemoryObjectPath, TwoInstructions);
		appendLoadInstruction(request, StartOfObject, LoadedData);
		appendLoadInstruction(request, OffsetPastTheEnd, LoadedData);
		MessageParser::execute(request);

		checkObjectFailure(ErrorHandler::InvalidMemoryOffset, RequestVerificationService::FailedStartOfExecution);
		CHECK(readObject().compare(InitialObjectContents) == 0);
	}

	SECTION("Reject an object that does not exist") {
		Message request = createObjectRequest(MemoryManagementService::LoadObjectMemoryData, MissingObjectPath, OneInstruction);
		appendLoadInstruction(request, StartOfObject, LoadedData);
		MessageParser::execute(request);

		checkObjectFailure(ErrorHandler::MemoryObjectDoesNotExist, RequestVerificationService::FailedStartOfExecution);
	}

	SECTION("Reject a directory") {
		Message request = createObjectRequest(MemoryManagementService::LoadObjectMemoryData, DirectoryPath, OneInstruction);
		appendLoadInstruction(request, StartOfObject, LoadedData);
		MessageParser::execute(request);

		checkObjectFailure(ErrorHandler::ObjectPathIsInvalid, RequestVerificationService::FailedStartOfExecution);
	}

	SECTION("Reject a locked object") {
		REQUIRE(lockFile(MemoryObjectPath).has_value());

		Message request = createObjectRequest(MemoryManagementService::LoadObjectMemoryData, MemoryObjectPath, OneInstruction);
		appendLoadInstruction(request, StartOfObject, LoadedData);
		MessageParser::execute(request);

		checkObjectFailure(ErrorHandler::MemoryObjectIsWriteProtected, RequestVerificationService::FailedStartOfExecution);
		CHECK(readObject().compare(InitialObjectContents) == 0);
	}

	SECTION("Reject a request without instructions") {
		Message request = createObjectRequest(MemoryManagementService::LoadObjectMemoryData, MemoryObjectPath, NoInstructions);
		MessageParser::execute(request);

		checkObjectFailure(ErrorHandler::NoInstructionsInRequest, RequestVerificationService::FailedStartOfExecution);
	}

	SECTION("A failed write fails the completion of execution") {
		fs::permissions(MemoryObjectHostPath, fs::perms::owner_write);

		Message request = createObjectRequest(MemoryManagementService::LoadObjectMemoryData, MemoryObjectPath, OneInstruction);
		appendLoadInstruction(request, StartOfObject, LoadedData);
		request.acknowledgementFlags = Message::CompletionOfExecutionFlag;
		MessageParser::execute(request);

		checkObjectFailure(ErrorHandler::MemoryWriteError, RequestVerificationService::FailedCompletionOfExecution);
		fs::permissions(MemoryObjectHostPath, fs::perms::owner_read | fs::perms::owner_write);
		CHECK(readObject().compare(InitialObjectContents) == 0);
	}

	fs::remove_all(ObjectDirectory);
}

TEST_CASE("TC[6,3] Dump Object Memory Data", "[service][st06]") {
	initializeObject();

	const size_t LargestArea =
	    ECSSMaxMessageSize - ReportHeaderSize - sizeof(FileOffset) - sizeof(MemoryDataLength);

	SECTION("Dump one area") {
		constexpr FileOffset Offset = 2;
		constexpr FileDataLength Length = 5;

		Message request = createObjectRequest(MemoryManagementService::DumpObjectMemoryData, MemoryObjectPath, OneInstruction);
		appendAreaInstruction(request, Offset, Length);
		MessageParser::execute(request);

		CHECK(ServiceTests::hasNoErrors());
		checkObjectReport(MemoryManagementService::DumpedObjectMemoryDataReport, {{Offset, "23456"}});
	}

	SECTION("Dump several areas") {
		constexpr FileOffset SecondOffset = 7;
		constexpr FileDataLength Length = 3;

		Message request = createObjectRequest(MemoryManagementService::DumpObjectMemoryData, MemoryObjectPath, TwoInstructions);
		appendAreaInstruction(request, StartOfObject, Length);
		appendAreaInstruction(request, SecondOffset, Length);
		MessageParser::execute(request);

		CHECK(ServiceTests::hasNoErrors());
		checkObjectReport(MemoryManagementService::DumpedObjectMemoryDataReport, {{StartOfObject, "012"}, {SecondOffset, "789"}});
	}

	SECTION("Dump binary data beyond ECSSMaxStringSize without truncation") {
		const auto contents = binaryContents(MoreThanAString);
		writeObject(contents);

		Message request = createObjectRequest(MemoryManagementService::DumpObjectMemoryData, MemoryObjectPath, OneInstruction);
		appendAreaInstruction(request, StartOfObject, contents.size());
		MessageParser::execute(request);

		CHECK(ServiceTests::hasNoErrors());
		checkObjectReport(MemoryManagementService::DumpedObjectMemoryDataReport, {{StartOfObject, contents}});
	}

	SECTION("The report leaves out an area that goes past the end") {
		constexpr FileOffset ThirdOffset = 7;
		constexpr FileDataLength Length = 3;
		constexpr FileOffset OffsetPastTheEnd = InitialObjectContents.size() - Length + BytesPastTheEnd;

		Message request = createObjectRequest(MemoryManagementService::DumpObjectMemoryData, MemoryObjectPath, ThreeInstructions);
		appendAreaInstruction(request, StartOfObject, Length);
		appendAreaInstruction(request, OffsetPastTheEnd, Length);
		appendAreaInstruction(request, ThirdOffset, Length);
		MessageParser::execute(request);

		checkObjectFailure(ErrorHandler::InvalidMemoryOffset, RequestVerificationService::FailedStartOfExecution, 2);
		checkObjectReport(MemoryManagementService::DumpedObjectMemoryDataReport,
		                  {{StartOfObject, "012"}, {ThirdOffset, "789"}}, 1);
	}

	SECTION("Reject an object that does not exist") {
		Message request = createObjectRequest(MemoryManagementService::DumpObjectMemoryData, MissingObjectPath, TwoInstructions);
		appendAreaInstruction(request, StartOfObject, OneByte);
		appendAreaInstruction(request, StartOfObject, OneByte);
		MessageParser::execute(request);

		checkObjectFailure(ErrorHandler::MemoryObjectDoesNotExist, RequestVerificationService::FailedStartOfExecution);
	}

	SECTION("Dump the largest area that fits in a report") {
		const std::string Contents(LargestArea, Filler);
		writeObject(Contents);

		Message request = createObjectRequest(MemoryManagementService::DumpObjectMemoryData, MemoryObjectPath, OneInstruction);
		appendAreaInstruction(request, StartOfObject, Contents.size());
		MessageParser::execute(request);

		CHECK(ServiceTests::hasNoErrors());
		checkObjectReport(MemoryManagementService::DumpedObjectMemoryDataReport, {{StartOfObject, Contents}});
		CHECK(ServiceTests::get(0).dataSize == ECSSMaxMessageSize);
	}

	SECTION("Reject a report that does not fit in one message") {
		const std::string Contents(LargestArea + OneByte, Filler);
		writeObject(Contents);

		Message request = createObjectRequest(MemoryManagementService::DumpObjectMemoryData, MemoryObjectPath, OneInstruction);
		appendAreaInstruction(request, StartOfObject, Contents.size());
		MessageParser::execute(request);

		checkObjectFailure(ErrorHandler::ObjectsDoNotFitInReport, RequestVerificationService::FailedStartOfExecution);
	}

	SECTION("Reject areas that together do not fit in one message") {
		constexpr FileDataLength Length = ECSSMaxMessageSize / ThreeInstructions;
		writeObject(std::string(ThreeInstructions * Length, Filler));
		fs::permissions(MemoryObjectHostPath, GENERATE(fs::perms::owner_all, fs::perms::owner_write));

		Message request = createObjectRequest(MemoryManagementService::DumpObjectMemoryData, MemoryObjectPath, ThreeInstructions);
		for (InstructionType instruction = 0; instruction < ThreeInstructions; instruction++) {
			appendAreaInstruction(request, instruction * Length, Length);
		}
		MessageParser::execute(request);

		checkObjectFailure(ErrorHandler::ObjectsDoNotFitInReport, RequestVerificationService::FailedStartOfExecution);
	}

	SECTION("A rejected request reports no invalid area") {
		const std::string Contents(LargestArea + OneByte, Filler);
		writeObject(Contents);
		const FileOffset OffsetPastTheEnd = Contents.size();

		Message request = createObjectRequest(MemoryManagementService::DumpObjectMemoryData, MemoryObjectPath, TwoInstructions);
		appendAreaInstruction(request, OffsetPastTheEnd, OneByte);
		appendAreaInstruction(request, StartOfObject, Contents.size());
		MessageParser::execute(request);

		CHECK_FALSE(ServiceTests::thrownError(ErrorHandler::InvalidMemoryOffset));
		checkObjectFailure(ErrorHandler::ObjectsDoNotFitInReport, RequestVerificationService::FailedStartOfExecution);
	}

	SECTION("Reject a request without instructions") {
		Message request = createObjectRequest(MemoryManagementService::DumpObjectMemoryData, MemoryObjectPath, NoInstructions);
		MessageParser::execute(request);

		checkObjectFailure(ErrorHandler::NoInstructionsInRequest, RequestVerificationService::FailedStartOfExecution);
	}

	SECTION("Reject a request that ends before N") {
		Message request(MemoryManagementService::ServiceType, MemoryManagementService::DumpObjectMemoryData, Message::TC,
		                ApplicationId);
		request.appendOctetString(MemoryObjectPath);
		MessageParser::execute(request);

		checkObjectFailure(ErrorHandler::MessageTooShort, RequestVerificationService::FailedAcceptanceReport);
	}

	SECTION("Reject a request that declares two instructions but supplies only one") {
		Message request = createObjectRequest(MemoryManagementService::DumpObjectMemoryData, MemoryObjectPath, TwoInstructions);
		appendAreaInstruction(request, StartOfObject, OneByte);
		MessageParser::execute(request);

		checkObjectFailure(ErrorHandler::MessageTooShort, RequestVerificationService::FailedAcceptanceReport);
	}

	SECTION("A failed read fails the completion of execution") {
		fs::permissions(MemoryObjectHostPath, fs::perms::owner_write);

		Message request = createObjectRequest(MemoryManagementService::DumpObjectMemoryData, MemoryObjectPath, OneInstruction);
		appendAreaInstruction(request, StartOfObject, OneByte);
		MessageParser::execute(request);

		checkObjectFailure(ErrorHandler::MemoryReadError, RequestVerificationService::FailedCompletionOfExecution);
	}

	fs::remove_all(ObjectDirectory);
}

TEST_CASE("TC[6,7] Check Object Memory Data", "[service][st06]") {
	initializeObject();

	constexpr size_t NotificationSize = sizeof(FileOffset) + sizeof(FileDataLength) + CRCHelper::CRCField;
	const auto MostAreas = static_cast<InstructionType>((ECSSMaxMessageSize - ReportHeaderSize) / NotificationSize);

	SECTION("Check one area") {
		constexpr FileOffset Offset = 2;
		constexpr FileDataLength Length = 5;

		Message request = createObjectRequest(MemoryManagementService::CheckObjectMemoryData, MemoryObjectPath, OneInstruction);
		appendAreaInstruction(request, Offset, Length);
		MessageParser::execute(request);

		CHECK(ServiceTests::hasNoErrors());
		checkObjectReport(MemoryManagementService::CheckedObjectMemoryDataReport, {{Offset, "23456"}});
	}

	SECTION("Check an area that takes several reads") {
		const auto contents = binaryContents(MoreThanAMessage);
		writeObject(contents);
		constexpr FileOffset Offset = 3;
		const auto Length = static_cast<FileDataLength>(contents.size() - Offset);

		Message request = createObjectRequest(MemoryManagementService::CheckObjectMemoryData, MemoryObjectPath, OneInstruction);
		appendAreaInstruction(request, Offset, Length);
		MessageParser::execute(request);

		CHECK(ServiceTests::hasNoErrors());
		checkObjectReport(MemoryManagementService::CheckedObjectMemoryDataReport,
		                  {{Offset, std::string_view(contents).substr(Offset)}});
	}

	SECTION("The report leaves out an area that goes past the end") {
		constexpr FileOffset SecondOffset = 7;
		constexpr FileDataLength Length = 3;
		constexpr FileOffset OffsetPastTheEnd = InitialObjectContents.size() - Length + BytesPastTheEnd;

		Message request = createObjectRequest(MemoryManagementService::CheckObjectMemoryData, MemoryObjectPath, ThreeInstructions);
		appendAreaInstruction(request, StartOfObject, Length);
		appendAreaInstruction(request, OffsetPastTheEnd, Length);
		appendAreaInstruction(request, SecondOffset, Length);
		MessageParser::execute(request);

		checkObjectFailure(ErrorHandler::InvalidMemoryOffset, RequestVerificationService::FailedStartOfExecution, 2);
		checkObjectReport(MemoryManagementService::CheckedObjectMemoryDataReport,
		                  {{StartOfObject, "012"}, {SecondOffset, "789"}}, 1);
	}

	SECTION("Check the most areas that fit in a report") {
		Message request = createObjectRequest(MemoryManagementService::CheckObjectMemoryData, MemoryObjectPath, MostAreas);
		std::vector<ExpectedArea> expectedAreas;
		for (InstructionType instruction = 0; instruction < MostAreas; instruction++) {
			const FileOffset offset = instruction % InitialObjectContents.size();
			appendAreaInstruction(request, offset, OneByte);
			expectedAreas.push_back({offset, InitialObjectContents.substr(offset, OneByte)});
		}
		MessageParser::execute(request);

		CHECK(ServiceTests::hasNoErrors());
		checkObjectReport(MemoryManagementService::CheckedObjectMemoryDataReport, expectedAreas);
		CHECK(ServiceTests::get(0).dataSize == ECSSMaxMessageSize);
	}

	SECTION("Reject a report that does not fit in one message") {
		fs::permissions(MemoryObjectHostPath, GENERATE(fs::perms::owner_all, fs::perms::owner_write));
		const InstructionType TooManyAreas = MostAreas + OneInstruction;
		Message request = createObjectRequest(MemoryManagementService::CheckObjectMemoryData, MemoryObjectPath, TooManyAreas);
		for (InstructionType instruction = 0; instruction < TooManyAreas; instruction++) {
			appendAreaInstruction(request, StartOfObject, OneByte);
		}
		MessageParser::execute(request);

		checkObjectFailure(ErrorHandler::ObjectsDoNotFitInReport, RequestVerificationService::FailedStartOfExecution);
	}

	SECTION("A failed read fails the completion of execution") {
		fs::permissions(MemoryObjectHostPath, fs::perms::owner_write);

		Message request = createObjectRequest(MemoryManagementService::CheckObjectMemoryData, MemoryObjectPath, OneInstruction);
		appendAreaInstruction(request, StartOfObject, OneByte);
		MessageParser::execute(request);

		checkObjectFailure(ErrorHandler::MemoryReadError, RequestVerificationService::FailedCompletionOfExecution);
	}

	fs::remove_all(ObjectDirectory);
}
