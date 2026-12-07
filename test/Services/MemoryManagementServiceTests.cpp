#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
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


/**
 * The directory that holds the memory objects of the ST[06] object tests, relative to the working directory
 */
constexpr const char* ObjectDirectory = "st06";

/**
 * The memory object of the ST[06] object tests, relative to the working directory
 */
constexpr const char* MemoryObjectHostPath = "st06/object";

/**
 * The full path of the memory object, which the requests carry as their base
 */
const Path MemoryObjectPath = ServiceTests::toFullPath(MemoryObjectHostPath);

const Path MissingObjectPath = ServiceTests::toFullPath("st06/missing");

const Path DirectoryPath = ServiceTests::toFullPath(ObjectDirectory);

/**
 * The contents of the memory object at the start of each section
 */
const std::string InitialObjectContents = "0123456789";

const std::string LoadedData = "abc";

/**
 * The byte that fills the data of the tests that need more data than a string holds
 */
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

/**
 * The size of the base and N at the start of a TM[6,4] or TM[6,8] report
 */
const size_t ReportHeaderSize = sizeof(uint16_t) + MemoryObjectPath.size() + sizeof(InstructionType);

/**
 * Replaces the contents of the memory object
 */
static void writeObject(const std::string& contents) {
	std::ofstream(MemoryObjectHostPath, std::ios::binary) << contents;
}

/**
 * Reads the whole memory object
 */
static std::string readObject() {
	std::ifstream file(MemoryObjectHostPath, std::ios::binary);
	return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}

/**
 * Creates an ST[06] object request with its base and its number of instructions
 */
static Message createObjectRequest(MemoryManagementService::MessageType messageType, const Path& base,
                                   InstructionType numberOfInstructions) {
	Message request(MemoryManagementService::ServiceType, messageType, Message::TC, ApplicationId);
	request.appendOctetString(base);
	request.append<InstructionType>(numberOfInstructions);
	return request;
}

/**
 * Appends a TC[6,1] instruction that loads @p data at @p offset
 */
static void appendLoadInstruction(Message& request, FileOffset offset, const std::string& data) {
	request.append<FileOffset>(offset);
	request.appendOctetString(String<ECSSMaxMessageSize>(data.c_str()));
}

/**
 * Appends a TC[6,3] or TC[6,7] instruction for the @p length bytes from @p offset
 */
static void appendAreaInstruction(Message& request, FileOffset offset, FileDataLength length) {
	request.append<FileOffset>(offset);
	request.append<FileDataLength>(length);
}

/**
 * Reads the dumped data of a TM[6,4] notification, which follows its offset
 */
static std::string readDumpedData(Message& report) {
	const auto dumpedData = report.readOctetString<ECSSMaxMessageSize>();
	return {dumpedData.data(), dumpedData.size()};
}

/**
 * Calculates the checksum of @p data that TM[6,8] reports
 */
static CRCSize calculateChecksum(const std::string& data) {
	return CRCHelper::calculateCRC(reinterpret_cast<const uint8_t*>(data.data()), data.size());
}

TEST_CASE("TC[6,1] Load Object Memory Data", "[service][st06]") {
	fs::remove_all(ObjectDirectory);
	fs::create_directory(ObjectDirectory);
	writeObject(InitialObjectContents);

	SECTION("Load data inside the object") {
		constexpr FileOffset Offset = 2;
		std::string expectedContents = InitialObjectContents;
		expectedContents.replace(Offset, LoadedData.size(), LoadedData);

		Message request = createObjectRequest(MemoryManagementService::LoadObjectMemoryData, MemoryObjectPath, OneInstruction);
		appendLoadInstruction(request, Offset, LoadedData);
		MessageParser::execute(request);

		CHECK(ServiceTests::hasNoErrors());
		CHECK(ServiceTests::count() == 0);
		CHECK(readObject() == expectedContents);
	}

	SECTION("Each instruction can start at the end that the instructions before it leave") {
		const std::string SecondData = "XYZ";
		const FileOffset FirstOffset = InitialObjectContents.size();
		const FileOffset SecondOffset = FirstOffset + LoadedData.size();

		Message request = createObjectRequest(MemoryManagementService::LoadObjectMemoryData, MemoryObjectPath, TwoInstructions);
		appendLoadInstruction(request, FirstOffset, LoadedData);
		appendLoadInstruction(request, SecondOffset, SecondData);
		MessageParser::execute(request);

		CHECK(ServiceTests::hasNoErrors());
		CHECK(readObject() == InitialObjectContents + LoadedData + SecondData);
	}

	SECTION("Load more data than a string holds") {
		const std::string Data(MoreThanAString, Filler);

		Message request = createObjectRequest(MemoryManagementService::LoadObjectMemoryData, MemoryObjectPath, OneInstruction);
		appendLoadInstruction(request, StartOfObject, Data);
		MessageParser::execute(request);

		CHECK(ServiceTests::hasNoErrors());
		CHECK(readObject() == Data);
	}

	SECTION("Reject data that is shorter than its length") {
		constexpr MemoryDataLength MissingBytes = 1;

		Message request = createObjectRequest(MemoryManagementService::LoadObjectMemoryData, MemoryObjectPath, OneInstruction);
		request.append<FileOffset>(StartOfObject);
		request.append<MemoryDataLength>(LoadedData.size() + MissingBytes);
		request.appendString(String<ECSSMaxMessageSize>(LoadedData.c_str()));
		MessageParser::execute(request);

		CHECK(ServiceTests::thrownError(ErrorHandler::MessageTooShort));
		REQUIRE(ServiceTests::hasOneMessage());
		CHECK(ServiceTests::get(0).messageType == RequestVerificationService::MessageType::FailedAcceptanceReport);
		CHECK(readObject() == InitialObjectContents);
	}

	SECTION("Reject a request that ends before N") {
		Message request(MemoryManagementService::ServiceType, MemoryManagementService::LoadObjectMemoryData, Message::TC,
		                ApplicationId);
		request.appendOctetString(MemoryObjectPath);
		MessageParser::execute(request);

		CHECK(ServiceTests::thrownError(ErrorHandler::MessageTooShort));
		REQUIRE(ServiceTests::hasOneMessage());
		CHECK(ServiceTests::get(0).messageType == RequestVerificationService::MessageType::FailedAcceptanceReport);
	}

	SECTION("Reject a request with fewer instructions than N") {
		Message request = createObjectRequest(MemoryManagementService::LoadObjectMemoryData, MemoryObjectPath, TwoInstructions);
		appendLoadInstruction(request, StartOfObject, LoadedData);
		MessageParser::execute(request);

		CHECK(ServiceTests::thrownError(ErrorHandler::MessageTooShort));
		REQUIRE(ServiceTests::hasOneMessage());
		CHECK(readObject() == InitialObjectContents);
	}

	SECTION("An instruction that starts past the end rejects the whole request") {
		const FileOffset OffsetPastTheEnd = InitialObjectContents.size() + BytesPastTheEnd;

		Message request = createObjectRequest(MemoryManagementService::LoadObjectMemoryData, MemoryObjectPath, TwoInstructions);
		appendLoadInstruction(request, StartOfObject, LoadedData);
		appendLoadInstruction(request, OffsetPastTheEnd, LoadedData);
		MessageParser::execute(request);

		CHECK(ServiceTests::thrownError(ErrorHandler::InvalidMemoryOffset));
		REQUIRE(ServiceTests::hasOneMessage());
		CHECK(ServiceTests::get(0).messageType == RequestVerificationService::MessageType::FailedStartOfExecution);
		CHECK(readObject() == InitialObjectContents);
	}

	SECTION("Reject an object that does not exist") {
		Message request = createObjectRequest(MemoryManagementService::LoadObjectMemoryData, MissingObjectPath, OneInstruction);
		appendLoadInstruction(request, StartOfObject, LoadedData);
		MessageParser::execute(request);

		CHECK(ServiceTests::thrownError(ErrorHandler::MemoryObjectDoesNotExist));
		REQUIRE(ServiceTests::hasOneMessage());
		CHECK(ServiceTests::get(0).messageType == RequestVerificationService::MessageType::FailedStartOfExecution);
	}

	SECTION("Reject a directory") {
		Message request = createObjectRequest(MemoryManagementService::LoadObjectMemoryData, DirectoryPath, OneInstruction);
		appendLoadInstruction(request, StartOfObject, LoadedData);
		MessageParser::execute(request);

		CHECK(ServiceTests::thrownError(ErrorHandler::MemoryObjectDoesNotExist));
		REQUIRE(ServiceTests::hasOneMessage());
	}

	SECTION("Reject a locked object") {
		REQUIRE(lockFile(MemoryObjectPath).has_value());

		Message request = createObjectRequest(MemoryManagementService::LoadObjectMemoryData, MemoryObjectPath, OneInstruction);
		appendLoadInstruction(request, StartOfObject, LoadedData);
		MessageParser::execute(request);

		CHECK(ServiceTests::thrownError(ErrorHandler::MemoryObjectIsWriteProtected));
		REQUIRE(ServiceTests::hasOneMessage());
		CHECK(ServiceTests::get(0).messageType == RequestVerificationService::MessageType::FailedStartOfExecution);
		CHECK(readObject() == InitialObjectContents);
	}

	SECTION("Reject a request without instructions") {
		Message request = createObjectRequest(MemoryManagementService::LoadObjectMemoryData, MemoryObjectPath, NoInstructions);
		MessageParser::execute(request);

		CHECK(ServiceTests::thrownError(ErrorHandler::NoInstructionsInRequest));
		REQUIRE(ServiceTests::hasOneMessage());
		CHECK(ServiceTests::get(0).messageType == RequestVerificationService::MessageType::FailedStartOfExecution);
	}

	SECTION("A failed write fails the completion of execution") {
		fs::permissions(MemoryObjectHostPath, fs::perms::owner_write);

		Message request = createObjectRequest(MemoryManagementService::LoadObjectMemoryData, MemoryObjectPath, OneInstruction);
		appendLoadInstruction(request, StartOfObject, LoadedData);
		MessageParser::execute(request);

		CHECK(ServiceTests::thrownError(ErrorHandler::MemoryWriteError));
		REQUIRE(ServiceTests::hasOneMessage());
		CHECK(ServiceTests::get(0).messageType == RequestVerificationService::MessageType::FailedCompletionOfExecution);
		fs::permissions(MemoryObjectHostPath, fs::perms::owner_read | fs::perms::owner_write);
		CHECK(readObject() == InitialObjectContents);
	}

	fs::remove_all(ObjectDirectory);
}

TEST_CASE("TC[6,3] Dump Object Memory Data", "[service][st06]") {
	fs::remove_all(ObjectDirectory);
	fs::create_directory(ObjectDirectory);
	writeObject(InitialObjectContents);

	const size_t LargestArea =
	    ECSSMaxMessageSize - OneByte - ReportHeaderSize - sizeof(FileOffset) - sizeof(MemoryDataLength);

	SECTION("Dump one area") {
		constexpr FileOffset Offset = 2;
		constexpr FileDataLength Length = 5;

		Message request = createObjectRequest(MemoryManagementService::DumpObjectMemoryData, MemoryObjectPath, OneInstruction);
		appendAreaInstruction(request, Offset, Length);
		MessageParser::execute(request);

		CHECK(ServiceTests::hasNoErrors());
		REQUIRE(ServiceTests::hasOneMessage());
		Message report = ServiceTests::get(0);
		CHECK(report.messageType == MemoryManagementService::DumpedObjectMemoryDataReport);
		CHECK(report.readOctetString<FullPathSize>() == MemoryObjectPath);
		CHECK(report.read<InstructionType>() == OneInstruction);
		CHECK(report.read<FileOffset>() == Offset);
		CHECK(readDumpedData(report) == InitialObjectContents.substr(Offset, Length));
		CHECK(report.readPosition == report.dataSize);
	}

	SECTION("Dump several areas") {
		constexpr FileOffset SecondOffset = 7;
		constexpr FileDataLength Length = 3;

		Message request = createObjectRequest(MemoryManagementService::DumpObjectMemoryData, MemoryObjectPath, TwoInstructions);
		appendAreaInstruction(request, StartOfObject, Length);
		appendAreaInstruction(request, SecondOffset, Length);
		MessageParser::execute(request);

		CHECK(ServiceTests::hasNoErrors());
		REQUIRE(ServiceTests::hasOneMessage());
		Message report = ServiceTests::get(0);
		CHECK(report.readOctetString<FullPathSize>() == MemoryObjectPath);
		CHECK(report.read<InstructionType>() == TwoInstructions);
		CHECK(report.read<FileOffset>() == StartOfObject);
		CHECK(readDumpedData(report) == InitialObjectContents.substr(StartOfObject, Length));
		CHECK(report.read<FileOffset>() == SecondOffset);
		CHECK(readDumpedData(report) == InitialObjectContents.substr(SecondOffset, Length));
		CHECK(report.readPosition == report.dataSize);
	}

	SECTION("Dump more data than a string holds") {
		const std::string Contents(MoreThanAString, Filler);
		writeObject(Contents);

		Message request = createObjectRequest(MemoryManagementService::DumpObjectMemoryData, MemoryObjectPath, OneInstruction);
		appendAreaInstruction(request, StartOfObject, Contents.size());
		MessageParser::execute(request);

		CHECK(ServiceTests::hasNoErrors());
		REQUIRE(ServiceTests::hasOneMessage());
		Message report = ServiceTests::get(0);
		report.readOctetString<FullPathSize>();
		CHECK(report.read<InstructionType>() == OneInstruction);
		CHECK(report.read<FileOffset>() == StartOfObject);
		CHECK(readDumpedData(report) == Contents);
	}

	SECTION("The report leaves out an area that goes past the end") {
		constexpr FileOffset ThirdOffset = 7;
		constexpr FileDataLength Length = 3;
		const FileOffset OffsetPastTheEnd = InitialObjectContents.size() - Length + BytesPastTheEnd;
		constexpr uint64_t ExpectedMessages = 2;

		Message request = createObjectRequest(MemoryManagementService::DumpObjectMemoryData, MemoryObjectPath, ThreeInstructions);
		appendAreaInstruction(request, StartOfObject, Length);
		appendAreaInstruction(request, OffsetPastTheEnd, Length);
		appendAreaInstruction(request, ThirdOffset, Length);
		MessageParser::execute(request);

		CHECK(ServiceTests::thrownError(ErrorHandler::InvalidMemoryOffset));
		REQUIRE(ServiceTests::count() == ExpectedMessages);
		CHECK(ServiceTests::get(0).messageType == RequestVerificationService::MessageType::FailedStartOfExecution);
		Message report = ServiceTests::get(1);
		CHECK(report.messageType == MemoryManagementService::DumpedObjectMemoryDataReport);
		report.readOctetString<FullPathSize>();
		CHECK(report.read<InstructionType>() == TwoInstructions);
		CHECK(report.read<FileOffset>() == StartOfObject);
		CHECK(readDumpedData(report) == InitialObjectContents.substr(StartOfObject, Length));
		CHECK(report.read<FileOffset>() == ThirdOffset);
		CHECK(readDumpedData(report) == InitialObjectContents.substr(ThirdOffset, Length));
		CHECK(report.readPosition == report.dataSize);
	}

	SECTION("Reject an object that does not exist") {
		Message request = createObjectRequest(MemoryManagementService::DumpObjectMemoryData, MissingObjectPath, TwoInstructions);
		appendAreaInstruction(request, StartOfObject, OneByte);
		appendAreaInstruction(request, StartOfObject, OneByte);
		MessageParser::execute(request);

		CHECK(ServiceTests::thrownError(ErrorHandler::MemoryObjectDoesNotExist));
		REQUIRE(ServiceTests::hasOneMessage());
		CHECK(ServiceTests::get(0).messageType == RequestVerificationService::MessageType::FailedStartOfExecution);
	}

	SECTION("Dump the largest area that fits in a report") {
		const std::string Contents(LargestArea, Filler);
		writeObject(Contents);

		Message request = createObjectRequest(MemoryManagementService::DumpObjectMemoryData, MemoryObjectPath, OneInstruction);
		appendAreaInstruction(request, StartOfObject, Contents.size());
		MessageParser::execute(request);

		CHECK(ServiceTests::hasNoErrors());
		REQUIRE(ServiceTests::hasOneMessage());
		Message report = ServiceTests::get(0);
		report.readOctetString<FullPathSize>();
		report.read<InstructionType>();
		CHECK(report.read<FileOffset>() == StartOfObject);
		CHECK(readDumpedData(report) == Contents);
	}

	SECTION("Reject a report that does not fit in one message") {
		const std::string Contents(LargestArea + OneByte, Filler);
		writeObject(Contents);

		Message request = createObjectRequest(MemoryManagementService::DumpObjectMemoryData, MemoryObjectPath, OneInstruction);
		appendAreaInstruction(request, StartOfObject, Contents.size());
		MessageParser::execute(request);

		CHECK(ServiceTests::thrownError(ErrorHandler::ObjectsDoNotFitInReport));
		REQUIRE(ServiceTests::hasOneMessage());
		CHECK(ServiceTests::get(0).messageType == RequestVerificationService::MessageType::FailedStartOfExecution);
	}

	SECTION("Reject areas that together do not fit in one message") {
		constexpr FileDataLength Length = ECSSMaxMessageSize / ThreeInstructions;
		writeObject(std::string(ThreeInstructions * Length, Filler));

		Message request = createObjectRequest(MemoryManagementService::DumpObjectMemoryData, MemoryObjectPath, ThreeInstructions);
		for (InstructionType instruction = 0; instruction < ThreeInstructions; instruction++) {
			appendAreaInstruction(request, instruction * Length, Length);
		}
		MessageParser::execute(request);

		CHECK(ServiceTests::thrownError(ErrorHandler::ObjectsDoNotFitInReport));
		REQUIRE(ServiceTests::hasOneMessage());
	}

	SECTION("A rejected request reports no invalid area") {
		const std::string Contents(LargestArea + OneByte, Filler);
		writeObject(Contents);
		const FileOffset OffsetPastTheEnd = Contents.size();

		Message request = createObjectRequest(MemoryManagementService::DumpObjectMemoryData, MemoryObjectPath, TwoInstructions);
		appendAreaInstruction(request, OffsetPastTheEnd, OneByte);
		appendAreaInstruction(request, StartOfObject, Contents.size());
		MessageParser::execute(request);

		CHECK(ServiceTests::thrownError(ErrorHandler::ObjectsDoNotFitInReport));
		CHECK_FALSE(ServiceTests::thrownError(ErrorHandler::InvalidMemoryOffset));
		REQUIRE(ServiceTests::hasOneMessage());
	}

	SECTION("Reject a request without instructions") {
		Message request = createObjectRequest(MemoryManagementService::DumpObjectMemoryData, MemoryObjectPath, NoInstructions);
		MessageParser::execute(request);

		CHECK(ServiceTests::thrownError(ErrorHandler::NoInstructionsInRequest));
		REQUIRE(ServiceTests::hasOneMessage());
		CHECK(ServiceTests::get(0).messageType == RequestVerificationService::MessageType::FailedStartOfExecution);
	}

	SECTION("Reject a request that ends before N") {
		Message request(MemoryManagementService::ServiceType, MemoryManagementService::DumpObjectMemoryData, Message::TC,
		                ApplicationId);
		request.appendOctetString(MemoryObjectPath);
		MessageParser::execute(request);

		CHECK(ServiceTests::thrownError(ErrorHandler::MessageTooShort));
		REQUIRE(ServiceTests::hasOneMessage());
		CHECK(ServiceTests::get(0).messageType == RequestVerificationService::MessageType::FailedAcceptanceReport);
	}

	SECTION("Reject a request with fewer instructions than N") {
		Message request = createObjectRequest(MemoryManagementService::DumpObjectMemoryData, MemoryObjectPath, TwoInstructions);
		appendAreaInstruction(request, StartOfObject, OneByte);
		MessageParser::execute(request);

		CHECK(ServiceTests::thrownError(ErrorHandler::MessageTooShort));
		REQUIRE(ServiceTests::hasOneMessage());
		CHECK(ServiceTests::get(0).messageType == RequestVerificationService::MessageType::FailedAcceptanceReport);
	}

	SECTION("A failed read fails the completion of execution") {
		fs::permissions(MemoryObjectHostPath, fs::perms::owner_write);

		Message request = createObjectRequest(MemoryManagementService::DumpObjectMemoryData, MemoryObjectPath, OneInstruction);
		appendAreaInstruction(request, StartOfObject, OneByte);
		MessageParser::execute(request);

		CHECK(ServiceTests::thrownError(ErrorHandler::MemoryReadError));
		REQUIRE(ServiceTests::hasOneMessage());
		CHECK(ServiceTests::get(0).messageType == RequestVerificationService::MessageType::FailedCompletionOfExecution);
	}

	fs::remove_all(ObjectDirectory);
}

TEST_CASE("TC[6,7] Check Object Memory Data", "[service][st06]") {
	fs::remove_all(ObjectDirectory);
	fs::create_directory(ObjectDirectory);
	writeObject(InitialObjectContents);

	constexpr size_t NotificationSize = sizeof(FileOffset) + sizeof(FileDataLength) + CRCHelper::CRCField;
	const auto MostAreas = static_cast<InstructionType>((ECSSMaxMessageSize - OneByte - ReportHeaderSize) / NotificationSize);

	SECTION("Check one area") {
		constexpr FileOffset Offset = 2;
		constexpr FileDataLength Length = 5;

		Message request = createObjectRequest(MemoryManagementService::CheckObjectMemoryData, MemoryObjectPath, OneInstruction);
		appendAreaInstruction(request, Offset, Length);
		MessageParser::execute(request);

		CHECK(ServiceTests::hasNoErrors());
		REQUIRE(ServiceTests::hasOneMessage());
		Message report = ServiceTests::get(0);
		CHECK(report.messageType == MemoryManagementService::CheckedObjectMemoryDataReport);
		CHECK(report.readOctetString<FullPathSize>() == MemoryObjectPath);
		CHECK(report.read<InstructionType>() == OneInstruction);
		CHECK(report.read<FileOffset>() == Offset);
		CHECK(report.read<FileDataLength>() == Length);
		CHECK(report.read<CRCSize>() == calculateChecksum(InitialObjectContents.substr(Offset, Length)));
		CHECK(report.readPosition == report.dataSize);
	}

	SECTION("Check an area that takes several reads") {
		std::string contents;
		while (contents.size() < MoreThanAMessage) {
			contents += InitialObjectContents;
		}
		writeObject(contents);
		constexpr FileOffset Offset = 3;
		const auto Length = static_cast<FileDataLength>(contents.size() - Offset);

		Message request = createObjectRequest(MemoryManagementService::CheckObjectMemoryData, MemoryObjectPath, OneInstruction);
		appendAreaInstruction(request, Offset, Length);
		MessageParser::execute(request);

		CHECK(ServiceTests::hasNoErrors());
		REQUIRE(ServiceTests::hasOneMessage());
		Message report = ServiceTests::get(0);
		report.readOctetString<FullPathSize>();
		CHECK(report.read<InstructionType>() == OneInstruction);
		CHECK(report.read<FileOffset>() == Offset);
		CHECK(report.read<FileDataLength>() == Length);
		CHECK(report.read<CRCSize>() == calculateChecksum(contents.substr(Offset, Length)));
	}

	SECTION("The report leaves out an area that goes past the end") {
		constexpr FileOffset SecondOffset = 7;
		constexpr FileDataLength Length = 3;
		const FileOffset OffsetPastTheEnd = InitialObjectContents.size() - Length + BytesPastTheEnd;
		constexpr uint64_t ExpectedMessages = 2;

		Message request = createObjectRequest(MemoryManagementService::CheckObjectMemoryData, MemoryObjectPath, ThreeInstructions);
		appendAreaInstruction(request, StartOfObject, Length);
		appendAreaInstruction(request, OffsetPastTheEnd, Length);
		appendAreaInstruction(request, SecondOffset, Length);
		MessageParser::execute(request);

		CHECK(ServiceTests::thrownError(ErrorHandler::InvalidMemoryOffset));
		REQUIRE(ServiceTests::count() == ExpectedMessages);
		CHECK(ServiceTests::get(0).messageType == RequestVerificationService::MessageType::FailedStartOfExecution);
		Message report = ServiceTests::get(1);
		CHECK(report.messageType == MemoryManagementService::CheckedObjectMemoryDataReport);
		report.readOctetString<FullPathSize>();
		CHECK(report.read<InstructionType>() == TwoInstructions);
		CHECK(report.read<FileOffset>() == StartOfObject);
		CHECK(report.read<FileDataLength>() == Length);
		CHECK(report.read<CRCSize>() == calculateChecksum(InitialObjectContents.substr(StartOfObject, Length)));
		CHECK(report.read<FileOffset>() == SecondOffset);
		CHECK(report.read<FileDataLength>() == Length);
		CHECK(report.read<CRCSize>() == calculateChecksum(InitialObjectContents.substr(SecondOffset, Length)));
		CHECK(report.readPosition == report.dataSize);
	}

	SECTION("Check the most areas that fit in a report") {
		Message request = createObjectRequest(MemoryManagementService::CheckObjectMemoryData, MemoryObjectPath, MostAreas);
		for (InstructionType instruction = 0; instruction < MostAreas; instruction++) {
			appendAreaInstruction(request, StartOfObject, OneByte);
		}
		MessageParser::execute(request);

		CHECK(ServiceTests::hasNoErrors());
		REQUIRE(ServiceTests::hasOneMessage());
		Message report = ServiceTests::get(0);
		report.readOctetString<FullPathSize>();
		CHECK(report.read<InstructionType>() == MostAreas);
		CHECK(report.dataSize == ReportHeaderSize + MostAreas * NotificationSize);
	}

	SECTION("Reject a report that does not fit in one message") {
		const InstructionType TooManyAreas = MostAreas + OneInstruction;
		Message request = createObjectRequest(MemoryManagementService::CheckObjectMemoryData, MemoryObjectPath, TooManyAreas);
		for (InstructionType instruction = 0; instruction < TooManyAreas; instruction++) {
			appendAreaInstruction(request, StartOfObject, OneByte);
		}
		MessageParser::execute(request);

		CHECK(ServiceTests::thrownError(ErrorHandler::ObjectsDoNotFitInReport));
		REQUIRE(ServiceTests::hasOneMessage());
		CHECK(ServiceTests::get(0).messageType == RequestVerificationService::MessageType::FailedStartOfExecution);
	}

	SECTION("A failed read fails the completion of execution") {
		fs::permissions(MemoryObjectHostPath, fs::perms::owner_write);

		Message request = createObjectRequest(MemoryManagementService::CheckObjectMemoryData, MemoryObjectPath, OneInstruction);
		appendAreaInstruction(request, StartOfObject, OneByte);
		MessageParser::execute(request);

		CHECK(ServiceTests::thrownError(ErrorHandler::MemoryReadError));
		REQUIRE(ServiceTests::hasOneMessage());
		CHECK(ServiceTests::get(0).messageType == RequestVerificationService::MessageType::FailedCompletionOfExecution);
	}

	fs::remove_all(ObjectDirectory);
}
