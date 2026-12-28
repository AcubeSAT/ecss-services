#include <Message.hpp>
#include <ServicePool.hpp>
#include <Services/FileManagementService.hpp>
#include <catch2/catch_all.hpp>
#include <etl/String.hpp>
#include <filesystem>
#include <fstream>
#include <limits>
#include <map>
#include <string>
#include <string_view>
#include "Platform/x86/Helpers/TestFilesystem.hpp"
#include "ServiceTests.hpp"

namespace fs = std::filesystem;

static std::string_view readReportedPath(Message& report) {
	const auto bytes = report.readOctetStringView();
	REQUIRE(bytes.has_value());
	return {reinterpret_cast<const char*>(bytes->data()), bytes->size()};
}

static void checkTruncatedRequest(Message& request) {
	const uint16_t size = request.dataSize;
	request.dataSize = GENERATE_COPY(range(uint16_t{0}, size));
	CAPTURE(request.messageType, request.dataSize);
	MessageParser::execute(request);
	CHECK(ServiceTests::thrownError(ErrorHandler::MessageTooShort));
	CHECK(ServiceTests::countErrors() == 1);
}

TEST_CASE("Reject a truncated path in TC[23,1-12]", "[service][st23]") {
	using Type = FileManagementService::MessageType;
	const auto type = GENERATE(Type::CreateFile, Type::DeleteFile, Type::ReportAttributes, Type::LockFile,
	                           Type::UnlockFile, Type::FindFiles, Type::CreateDirectory, Type::DeleteDirectory,
	                           Type::RenameDirectory, Type::ReportSummaryDirectory);
	Message request(FileManagementService::ServiceType, type, Message::TC, 0);
	request.appendOctetString(Filesystem::ObjectPath("st23"));
	if (type != Type::ReportSummaryDirectory) {
		request.appendOctetString(Filesystem::ObjectPath("object"));
	}
	if (type == Type::RenameDirectory) {
		request.appendOctetString(Filesystem::ObjectPath("new"));
	}

	checkTruncatedRequest(request);
}

static Message createFileRequest(const char* repository, const char* fileName) {
	Message request(FileManagementService::ServiceType, FileManagementService::CreateFile, Message::TC, 0);
	request.appendOctetString(Filesystem::ObjectPath(repository));
	request.appendOctetString(Filesystem::ObjectPath(fileName));
	return request;
}

TEST_CASE("Create a file TC[23,1]", "[service][st23]") {
	constexpr uint32_t UnboundedFileSize = 0;
	fs::create_directories("st23");

	SECTION("Create an unbounded file with the requested lock status") {
		Message message = createFileRequest("st23", "create_file_1");
		const bool isFileLocked = GENERATE(false, true);
		message.appendUint32(UnboundedFileSize);
		message.appendBoolean(isFileLocked);
		MessageParser::execute(message);

		CHECK(ServiceTests::hasNoErrors());
		REQUIRE(fs::exists("st23/create_file_1"));
		const auto lockStatus = Filesystem::getFileLockStatus(ServiceTests::toFullPath("st23/create_file_1"));
		CHECK((lockStatus == Filesystem::FileLockStatus::Locked) == isFileLocked);
	}

	SECTION("Reject a nonzero maximum size for an unbounded file") {
		Message message = createFileRequest("st23", "create_file_1");
		const uint32_t maxFileSizeBytes = GENERATE(1U, std::numeric_limits<uint32_t>::max());
		message.appendUint32(maxFileSizeBytes);
		message.appendBoolean(false);
		MessageParser::execute(message);

		CHECK(ServiceTests::countErrors() == 1);
		CHECK(ServiceTests::thrownError(ErrorHandler::SizeOfFileIsOutOfBounds));
		CHECK_FALSE(fs::exists("st23/create_file_1"));
	}

	SECTION("Reject an incomplete maximum size or missing lock status") {
		Message message = createFileRequest("st23", "create_file_1");
		SECTION("Only the lock status is present") {
			message.appendBoolean(false);
		}
		SECTION("Only the maximum size is present") {
			message.appendUint32(UnboundedFileSize);
		}
		MessageParser::execute(message);

		CHECK(ServiceTests::thrownError(ErrorHandler::MessageTooShort));
		CHECK(ServiceTests::countErrors() == 1);
		CHECK_FALSE(fs::exists("st23/create_file_1"));
	}

	SECTION("Repository name has a wildcard") {
		Message message = createFileRequest("test1*", "test2");
		message.appendUint32(UnboundedFileSize);
		message.appendBoolean(false);
		MessageParser::execute(message);
		CHECK(ServiceTests::countErrors() == 1);
		CHECK(ServiceTests::thrownError(ErrorHandler::UnexpectedWildcard));
	}

	SECTION("The repository path leads to a file instead of a directory") {
		std::ofstream file("st23/create_file_2");
		file.close();
		Message message = createFileRequest("st23/create_file_2", "test3");
		message.appendUint32(UnboundedFileSize);
		message.appendBoolean(false);
		MessageParser::execute(message);
		CHECK(ServiceTests::countErrors() == 1);
		CHECK(ServiceTests::thrownError(ErrorHandler::RepositoryPathLeadsToFile));
	}

	SECTION("File name has a wildcard") {
		Message message = createFileRequest("test1", "test2*");
		message.appendUint32(UnboundedFileSize);
		message.appendBoolean(false);
		MessageParser::execute(message);
		CHECK(ServiceTests::countErrors() == 1);
		CHECK(ServiceTests::thrownError(ErrorHandler::UnexpectedWildcard));
	}

	SECTION("File already exists") {
		{
			std::ofstream file("st23/create_file_1");
			REQUIRE(file.is_open());
		}
		Message message = createFileRequest("st23", "create_file_1");
		message.appendUint32(UnboundedFileSize);
		message.appendBoolean(false);
		MessageParser::execute(message);
		CHECK(ServiceTests::countErrors() == 1);
		CHECK(ServiceTests::thrownError(ErrorHandler::FileAlreadyExists));
	}

	fs::remove_all("st23");
}

TEST_CASE("Delete a file TC[23,2]", "[service][st23]") {
	fs::create_directories("st23");
	std::ofstream fileToRemove("st23/file_to_remove_1");
	fileToRemove.close();

	SECTION("Good scenario") {
		Message message(FileManagementService::ServiceType, FileManagementService::MessageType::DeleteFile, Message::TC, 0);
		String<ECSSTCRequestStringSize> repo1 = "st23";
		String<ECSSTCRequestStringSize> file1 = "file_to_remove_1";
		message.appendOctetString(repo1);
		message.appendOctetString(file1);

		MessageParser::execute(message);
		CHECK(ServiceTests::countErrors() == 0);
		CHECK(fs::exists("st23/file_to_remove_1") == false);
	}

	SECTION("Repository name has a wildcard") {
		Message message4(FileManagementService::ServiceType, FileManagementService::MessageType::DeleteFile, Message::TC,
		                 0);
		String<ECSSTCRequestStringSize> repo4 = "test1*";
		String<ECSSTCRequestStringSize> file4 = "test2";
		message4.appendOctetString(repo4);
		message4.appendOctetString(file4);

		MessageParser::execute(message4);
		CHECK(ServiceTests::countErrors() == 1);
		CHECK(ServiceTests::thrownError(ErrorHandler::UnexpectedWildcard));
	}

	SECTION("File name has a wildcard") {
		Message message5(FileManagementService::ServiceType, FileManagementService::MessageType::DeleteFile, Message::TC,
		                 0);
		String<1024> repo5 = "test1";
		String<1024> file5 = "test2*";
		message5.appendOctetString(repo5);
		message5.appendOctetString(file5);

		MessageParser::execute(message5);
		CHECK(ServiceTests::countErrors() == 1);
		CHECK(ServiceTests::thrownError(ErrorHandler::UnexpectedWildcard));
	}

	SECTION("Object's repository is a file, so it cannot be removed with this TC") {
		std::ofstream fileAsRepository("st23/file_to_remove_2");
		fileAsRepository.close();
		Message message9(FileManagementService::ServiceType, FileManagementService::MessageType::DeleteFile, Message::TC,
		                 0);
		String<ECSSTCRequestStringSize> repo9 = "st23/file_to_remove_2";
		String<ECSSTCRequestStringSize> file9 = "test4";
		message9.appendOctetString(repo9);
		message9.appendOctetString(file9);

		MessageParser::execute(message9);
		CHECK(ServiceTests::countErrors() == 1);
		CHECK(ServiceTests::thrownError(ErrorHandler::RepositoryPathLeadsToFile));
	}

	fs::remove_all("st23");
}

TEST_CASE("Report attributes of a file TC[23,3]", "[service][st23]") {
	fs::create_directory("st23");
	std::ofstream file("st23/file_attribute_1");
	String<ECSSMaxStringSize> fileContents = "Hello, world!";
	file << fileContents.data();
	file.close();
	CHECK(fs::exists("st23/file_attribute_1"));

	SECTION("Good scenario") {
		Message message(FileManagementService::ServiceType, FileManagementService::MessageType::ReportAttributes,
		                Message::TC, 0);
		String<ECSSTCRequestStringSize> repo1 = "st23";
		String<ECSSTCRequestStringSize> file1 = "file_attribute_1";
		message.appendOctetString(repo1);
		message.appendOctetString(file1);

		MessageParser::execute(message);
		CHECK(ServiceTests::countErrors() == 0);
	}

	SECTION("The file size exceeds the TM[23,4] size field") {
		std::ofstream largeFile("st23/file_attribute_1", std::ios::binary);
		largeFile.seekp(std::numeric_limits<uint32_t>::max());
		largeFile.put('x');
		largeFile.close();
		REQUIRE(largeFile.good());

		Message message(FileManagementService::ServiceType, FileManagementService::ReportAttributes, Message::TC, 0);
		message.appendOctetString(Filesystem::ObjectPath("st23"));
		message.appendOctetString(Filesystem::ObjectPath("file_attribute_1"));
		MessageParser::execute(message);

		CHECK(ServiceTests::thrownError(ErrorHandler::ObjectsDoNotFitInReport));
		CHECK(ServiceTests::countErrors() == 1);
		for (size_t i = 0; i < ServiceTests::count(); i++) {
			CHECK(ServiceTests::get(i).serviceType != FileManagementService::ServiceType);
		}
	}

	SECTION("Repository name has a wildcard") {
		Message message4(FileManagementService::ServiceType, FileManagementService::MessageType::ReportAttributes,
		                 Message::TC, 0);
		String<ECSSTCRequestStringSize> repo4 = "test1*";
		String<ECSSTCRequestStringSize> file4 = "test2";
		message4.appendOctetString(repo4);
		message4.appendOctetString(file4);

		MessageParser::execute(message4);
		CHECK(ServiceTests::countErrors() == 1);
		CHECK(ServiceTests::thrownError(ErrorHandler::UnexpectedWildcard));
	}

	SECTION("File name has a wildcard") {
		Message message5(FileManagementService::ServiceType, FileManagementService::MessageType::ReportAttributes,
		                 Message::TC, 0);
		String<1024> repo5 = "test1";
		String<1024> file5 = "test2*";
		message5.appendOctetString(repo5);
		message5.appendOctetString(file5);

		MessageParser::execute(message5);
		CHECK(ServiceTests::countErrors() == 1);
		CHECK(ServiceTests::thrownError(ErrorHandler::UnexpectedWildcard));
	}

	SECTION("The object is not existent") {
		Message message7(FileManagementService::ServiceType, FileManagementService::MessageType::ReportAttributes,
		                 Message::TC, 0);
		String<ECSSTCRequestStringSize> repo7 = "st23";
		String<ECSSTCRequestStringSize> file7 = "missing_file_1";
		message7.appendOctetString(repo7);
		message7.appendOctetString(file7);

		MessageParser::execute(message7);
		CHECK(ServiceTests::countErrors() == 1);
		CHECK(ServiceTests::thrownError(ErrorHandler::ObjectDoesNotExist));
	}

	SECTION("The object's type a directory, not a file") {
		fs::create_directories("st23/directory_1");
		Message message8(FileManagementService::ServiceType, FileManagementService::MessageType::ReportAttributes,
		                 Message::TC, 0);
		String<ECSSTCRequestStringSize> repo8 = "st23";
		String<ECSSTCRequestStringSize> file8 = "directory_1";
		message8.appendOctetString(repo8);
		message8.appendOctetString(file8);

		MessageParser::execute(message8);
		CHECK(ServiceTests::countErrors() == 1);
		CHECK(ServiceTests::thrownError(ErrorHandler::AttemptedReportAttributesOnDirectory));
	}

	fs::remove_all("st23");
}

TEST_CASE("File attributes report TM[23,4]", "[service][st23]") {
	fs::create_directory("st23");
	std::ofstream file("st23/report");
	String<ECSSMaxStringSize> fileContents = "Hello, world!";
	file << fileContents.data();
	file.close();

	const auto [repositoryPath, fileName] = GENERATE(table<const char*, const char*>({
	    {"st23", "report"},
	    {"//st23///", "/report/"}}));
	Message message(FileManagementService::ServiceType, FileManagementService::MessageType::ReportAttributes,
	                Message::TC, 0);
	message.appendOctetString(Filesystem::ObjectPath(repositoryPath));
	message.appendOctetString(Filesystem::ObjectPath(fileName));
	MessageParser::execute(message);

	CHECK(ServiceTests::hasNoErrors());
	REQUIRE(ServiceTests::hasOneMessage());
	Message report = ServiceTests::get(0);
	CHECK(report.serviceType == FileManagementService::ServiceType);
	CHECK(report.messageType == FileManagementService::MessageType::CreateAttributesReport);
	CHECK(readReportedPath(report) == "st23");
	CHECK(readReportedPath(report) == "report");
	CHECK(report.readUint32() == fileContents.size());
	const bool isLocked = report.readBoolean();
	CHECK_FALSE(isLocked);
	CHECK(report.readPosition == report.dataSize);

	fs::remove_all("st23");
}

TEST_CASE("Lock a file TC[23,5]", "[service][st23]") {
	fs::create_directory("st23");

	SECTION("Good scenario") {
		std::ofstream fileToLock("st23/file_to_lock");
		fileToLock.close();
		Message message(FileManagementService::ServiceType, FileManagementService::MessageType::LockFile, Message::TC, 0);
		String<ECSSTCRequestStringSize> repo1 = "st23";
		String<ECSSTCRequestStringSize> file1 = "file_to_lock";
		message.appendOctetString(repo1);
		message.appendOctetString(file1);

		MessageParser::execute(message);
		fs::perms permissions = fs::status("st23/file_to_lock").permissions();
		CHECK(ServiceTests::countErrors() == 0);
		CHECK((permissions & fs::perms::owner_write) == fs::perms::none);
	}

	SECTION("Repository name has a wildcard") {
		Message message4(FileManagementService::ServiceType, FileManagementService::MessageType::LockFile, Message::TC, 0);
		String<ECSSTCRequestStringSize> repo4 = "test1*";
		String<ECSSTCRequestStringSize> file4 = "test2";
		message4.appendOctetString(repo4);
		message4.appendOctetString(file4);

		MessageParser::execute(message4);
		CHECK(ServiceTests::countErrors() == 1);
		CHECK(ServiceTests::thrownError(ErrorHandler::UnexpectedWildcard));
	}

	SECTION("File name has a wildcard") {
		Message message5(FileManagementService::ServiceType, FileManagementService::MessageType::LockFile, Message::TC, 0);
		String<1024> repo5 = "test1";
		String<1024> file5 = "test2*";
		message5.appendOctetString(repo5);
		message5.appendOctetString(file5);

		MessageParser::execute(message5);
		CHECK(ServiceTests::countErrors() == 1);
		CHECK(ServiceTests::thrownError(ErrorHandler::UnexpectedWildcard));
	}

	SECTION("File does not exist") {
		Message message(FileManagementService::ServiceType, FileManagementService::MessageType::LockFile, Message::TC, 0);
		String<ECSSTCRequestStringSize> repo1 = "st23";
		String<ECSSTCRequestStringSize> file1 = "file_to_lock";
		message.appendOctetString(repo1);
		message.appendOctetString(file1);

		MessageParser::execute(message);
		CHECK(ServiceTests::countErrors() == 1);
		CHECK(ServiceTests::thrownError(ErrorHandler::ObjectDoesNotExist));
	}

	SECTION("Object's repository is a directory, so it cannot be locked with this TC") {
		fs::create_directories("st23/directory_1");
		Message message9(FileManagementService::ServiceType, FileManagementService::MessageType::LockFile, Message::TC, 0);
		String<ECSSTCRequestStringSize> repo9 = "st23";
		String<ECSSTCRequestStringSize> file9 = "directory_1";
		message9.appendOctetString(repo9);
		message9.appendOctetString(file9);

		MessageParser::execute(message9);
		CHECK(ServiceTests::countErrors() == 1);
		CHECK(ServiceTests::thrownError(ErrorHandler::AttemptedAccessModificationOnDirectory));
	}

	fs::remove_all("st23");
}

TEST_CASE("Unlock a file TC[23,6]", "[service][st23]") {
	fs::create_directory("st23");

	SECTION("Good scenario") {
		std::ofstream fileToUnlock("st23/file_to_unlock");
		fileToUnlock.close();
		Message message(FileManagementService::ServiceType, FileManagementService::MessageType::UnlockFile, Message::TC, 0);
		String<ECSSTCRequestStringSize> repo1 = "st23";
		String<ECSSTCRequestStringSize> file1 = "file_to_unlock";
		message.appendOctetString(repo1);
		message.appendOctetString(file1);

		MessageParser::execute(message);
		auto permissions = fs::status("st23/file_to_unlock").permissions();
		CHECK(ServiceTests::countErrors() == 0);
		CHECK((permissions & fs::perms::owner_write) == fs::perms::owner_write);
	}

	SECTION("Repository name has a wildcard") {
		Message message4(FileManagementService::ServiceType, FileManagementService::MessageType::UnlockFile, Message::TC, 0);
		String<ECSSTCRequestStringSize> repo4 = "test1*";
		String<ECSSTCRequestStringSize> file4 = "test2";
		message4.appendOctetString(repo4);
		message4.appendOctetString(file4);

		MessageParser::execute(message4);
		CHECK(ServiceTests::countErrors() == 1);
		CHECK(ServiceTests::thrownError(ErrorHandler::UnexpectedWildcard));
	}

	SECTION("File name has a wildcard") {
		Message message5(FileManagementService::ServiceType, FileManagementService::MessageType::UnlockFile, Message::TC, 0);
		String<1024> repo5 = "test1";
		String<1024> file5 = "test2*";
		message5.appendOctetString(repo5);
		message5.appendOctetString(file5);

		MessageParser::execute(message5);
		CHECK(ServiceTests::countErrors() == 1);
		CHECK(ServiceTests::thrownError(ErrorHandler::UnexpectedWildcard));
	}

	SECTION("File does not exist") {
		Message message(FileManagementService::ServiceType, FileManagementService::MessageType::UnlockFile, Message::TC, 0);
		String<ECSSTCRequestStringSize> repo1 = "st23";
		String<ECSSTCRequestStringSize> file1 = "file_to_lock";
		message.appendOctetString(repo1);
		message.appendOctetString(file1);

		MessageParser::execute(message);
		CHECK(ServiceTests::countErrors() == 1);
		CHECK(ServiceTests::thrownError(ErrorHandler::ObjectDoesNotExist));
	}

	SECTION("Object's repository is a directory, so it cannot be unlocked with this TC") {
		fs::create_directories("st23/directory_1");
		Message message9(FileManagementService::ServiceType, FileManagementService::MessageType::UnlockFile, Message::TC, 0);
		String<ECSSTCRequestStringSize> repo9 = "st23";
		String<ECSSTCRequestStringSize> file9 = "directory_1";
		message9.appendOctetString(repo9);
		message9.appendOctetString(file9);

		MessageParser::execute(message9);
		CHECK(ServiceTests::countErrors() == 1);
		CHECK(ServiceTests::thrownError(ErrorHandler::AttemptedAccessModificationOnDirectory));
	}

	fs::remove_all("st23");
}

static void requestFindFiles(const char* repositoryPath, const char* searchPattern) {
	Message request(FileManagementService::ServiceType, FileManagementService::MessageType::FindFiles, Message::TC, 0);
	request.appendOctetString(Filesystem::ObjectPath(repositoryPath));
	request.appendOctetString(Filesystem::ObjectPath(searchPattern));
	MessageParser::execute(request);
}

static uint8_t readFileCount(Message& report) {
	readReportedPath(report);
	readReportedPath(report);
	return report.readUint8();
}

TEST_CASE("Find files TC[23,7]", "[service][st23]") {
	constexpr int expectedErrors = 1;
	fs::create_directory("st23");

	SECTION("Good scenario") {
		constexpr uint8_t expectedFiles = 3;
		std::ofstream("st23/file1.txt").close();
		std::ofstream("st23/file2.txt").close();
		std::ofstream("st23/file3.png").close();
		fs::create_directory("st23/fileDirectory");

		requestFindFiles("st23", "*file*");
		CHECK(ServiceTests::hasNoErrors());
		REQUIRE(ServiceTests::hasOneMessage());
		Message report = ServiceTests::get(0);
		CHECK(report.messageType == FileManagementService::MessageType::FoundFilesReport);
		CHECK(readFileCount(report) == expectedFiles);
	}

	SECTION("Files that don't match and files in sub-directories are left out") {
		constexpr uint8_t expectedFiles = 1;
		const String<Filesystem::FullPathSize> foundFile = "st23/file1.txt";
		std::ofstream(foundFile.c_str()).close();
		std::ofstream("st23/file2.png").close();
		std::ofstream("st23/other.txt").close();
		fs::create_directory("st23/fileDirectory");
		std::ofstream("st23/fileDirectory/file3.txt").close();

		requestFindFiles("st23", "file*.txt");
		CHECK(ServiceTests::hasNoErrors());
		REQUIRE(ServiceTests::hasOneMessage());
		Message report = ServiceTests::get(0);
		CHECK(readFileCount(report) == expectedFiles);
		CHECK(readReportedPath(report) == ServiceTests::toFullPath(foundFile.c_str()).c_str());
	}

	SECTION("No file matches") {
		constexpr uint8_t expectedFiles = 0;
		const String<ECSSTCRequestStringSize> repo = "st23";
		const String<ECSSTCRequestStringSize> searchPattern = "*.txt";
		std::ofstream("st23/file.png").close();

		requestFindFiles(repo.c_str(), searchPattern.c_str());
		CHECK(ServiceTests::hasNoErrors());
		REQUIRE(ServiceTests::hasOneMessage());
		Message report = ServiceTests::get(0);
		CHECK(report.messageType == FileManagementService::MessageType::FoundFilesReport);
		CHECK(readReportedPath(report) == repo.c_str());
		CHECK(readReportedPath(report) == searchPattern.c_str());
		CHECK(report.readUint8() == expectedFiles);
		CHECK(report.readPosition == report.dataSize);
	}

	SECTION("The root repository gives full paths with one leading slash") {
		constexpr uint8_t ExpectedFiles = 1;
		const std::string RootFile = "st23root.txt";
		{
			std::ofstream file(RootFile);
			REQUIRE(file.is_open());
		}

		const char* root = GENERATE("", "/", "///");
		requestFindFiles(root, "st23root*");
		CHECK(ServiceTests::hasNoErrors());
		REQUIRE(ServiceTests::hasOneMessage());
		Message report = ServiceTests::get(0);
		CHECK(report.messageType == FileManagementService::MessageType::FoundFilesReport);
		CHECK(readReportedPath(report).empty());
		CHECK(readReportedPath(report) == "st23root*");
		CHECK(report.readUint8() == ExpectedFiles);
		CHECK(readReportedPath(report) == ServiceTests::toFullPath(RootFile).c_str());
		CHECK(report.readPosition == report.dataSize);
		CHECK(fs::remove(RootFile));
	}

	SECTION("The report contains normalized repository and file paths") {
		constexpr uint8_t ExpectedFiles = 1;
		const char* repositoryPath = GENERATE("/st23/sub/", "//st23///sub//");
		const std::string foundFile = "st23/sub/file.txt";
		fs::create_directories("st23/sub");
		{
			std::ofstream file(foundFile);
			REQUIRE(file.is_open());
		}

		requestFindFiles(repositoryPath, "*.txt");
		CHECK(ServiceTests::hasNoErrors());
		REQUIRE(ServiceTests::hasOneMessage());
		Message report = ServiceTests::get(0);
		CHECK(report.messageType == FileManagementService::MessageType::FoundFilesReport);
		CHECK(readReportedPath(report) == "st23/sub");
		CHECK(readReportedPath(report) == "*.txt");
		CHECK(report.readUint8() == ExpectedFiles);
		CHECK(readReportedPath(report) == ServiceTests::toFullPath(foundFile).c_str());
		CHECK(report.readPosition == report.dataSize);
	}

	SECTION("Repository name has a wildcard") {
		requestFindFiles("test1*", "*file*");
		CHECK(ServiceTests::countErrors() == expectedErrors);
		CHECK(ServiceTests::thrownError(ErrorHandler::UnexpectedWildcard));
	}

	SECTION("Repository path is invalid") {
		requestFindFiles("directory", "*file*");
		CHECK(ServiceTests::countErrors() == expectedErrors);
		CHECK(ServiceTests::thrownError(ErrorHandler::ExecutionStartErrorType::ObjectPathIsInvalid));
	}

	SECTION("Repository path leads to a file") {
		std::ofstream("st23/file").close();
		requestFindFiles("st23/file", "*");
		CHECK(ServiceTests::countErrors() == expectedErrors);
		CHECK(ServiceTests::thrownError(ErrorHandler::RepositoryPathLeadsToFile));
	}

	SECTION("Search patterns cannot contain slashes") {
		const char* searchPattern = GENERATE("directory/file*", "/file*", "file*/");
		requestFindFiles("st23", searchPattern);
		CHECK(ServiceTests::countErrors() == expectedErrors);
		CHECK(ServiceTests::thrownError(ErrorHandler::InvalidSearchPattern));
		REQUIRE(ServiceTests::hasOneMessage());
		CHECK(ServiceTests::get(0).messageType == RequestVerificationService::MessageType::FailedStartOfExecution);
	}

	SECTION("Search pattern is empty") {
		requestFindFiles("st23", "");
		CHECK(ServiceTests::countErrors() == expectedErrors);
		CHECK(ServiceTests::thrownError(ErrorHandler::InvalidSearchPattern));
		REQUIRE(ServiceTests::hasOneMessage());
		CHECK(ServiceTests::get(0).messageType == RequestVerificationService::MessageType::FailedStartOfExecution);
	}

	SECTION("Search pattern holds characters that object names can hold") {
		constexpr uint8_t expectedFiles = 1;
		const String<ECSSTCRequestStringSize> repo = "st23";
		const String<ECSSTCRequestStringSize> searchPattern = "a?b<c>*";
		const String<Filesystem::FullPathSize> foundFile = "st23/a?b<c>.txt";
		std::ofstream(foundFile.c_str()).close();

		requestFindFiles(repo.c_str(), searchPattern.c_str());
		CHECK(ServiceTests::hasNoErrors());
		REQUIRE(ServiceTests::hasOneMessage());
		Message report = ServiceTests::get(0);
		CHECK(readReportedPath(report) == repo.c_str());
		CHECK(readReportedPath(report) == searchPattern.c_str());
		CHECK(report.readUint8() == expectedFiles);
		CHECK(readReportedPath(report) == ServiceTests::toFullPath(foundFile.c_str()).c_str());
	}

	SECTION("File name is as long as an object path") {
		constexpr uint8_t expectedFiles = 1;
		const std::string foundFile = "st23/" + std::string(Filesystem::ObjectPathSize, 'f');
		std::ofstream(foundFile).close();

		requestFindFiles("st23", "*");
		CHECK(ServiceTests::hasNoErrors());
		REQUIRE(ServiceTests::hasOneMessage());
		Message report = ServiceTests::get(0);
		CHECK(readFileCount(report) == expectedFiles);
		CHECK(readReportedPath(report) == ServiceTests::toFullPath(foundFile).c_str());
	}

	SECTION("File name is longer than an object path") {
		constexpr size_t extraCharacters = 1;
		std::ofstream("st23/" + std::string(Filesystem::ObjectPathSize + extraCharacters, 'f')).close();

		requestFindFiles("st23", "*");
		CHECK(ServiceTests::countErrors() == expectedErrors);
		CHECK(ServiceTests::thrownError(ErrorHandler::UnknownExecutionCompletionError));
		REQUIRE(ServiceTests::hasOneMessage());
		CHECK(ServiceTests::get(0).messageType == RequestVerificationService::MessageType::FailedCompletionOfExecution);
	}

	fs::remove_all("st23");
}

TEST_CASE("Find files report TM[23,8]", "[service][st23]") {
	const String<ECSSTCRequestStringSize> repo = "st23";
	const String<ECSSTCRequestStringSize> searchPattern = "test*.png";
	const String<Filesystem::FullPathSize> foundFile = "st23/testfile1.png";
	constexpr uint8_t expectedFiles = 1;
	fs::create_directory(repo.c_str());
	std::ofstream(foundFile.c_str()).close();

	requestFindFiles(repo.c_str(), searchPattern.c_str());
	CHECK(ServiceTests::hasNoErrors());
	REQUIRE(ServiceTests::hasOneMessage());

	Message report = ServiceTests::get(0);
	CHECK(report.serviceType == FileManagementService::ServiceType);
	CHECK(report.messageType == FileManagementService::MessageType::FoundFilesReport);
	CHECK(readReportedPath(report) == repo.c_str());
	CHECK(readReportedPath(report) == searchPattern.c_str());
	CHECK(report.readUint8() == expectedFiles);
	CHECK(readReportedPath(report) == ServiceTests::toFullPath(foundFile.c_str()).c_str());
	CHECK(report.readPosition == report.dataSize);
	fs::remove_all(repo.c_str());
}

TEST_CASE("Find files beyond the report limits TC[23,7]", "[service][st23]") {
	constexpr int expectedErrors = 1;
	const String<ECSSTCRequestStringSize> repo = "st23";
	fs::create_directory(repo.c_str());

	SECTION("Matching files that fill the filesystem's list") {
		for (size_t file = 0; file < Filesystem::MaxFoundFiles; file++) {
			std::ofstream("st23/file" + std::to_string(file)).close();
		}

		requestFindFiles(repo.c_str(), "file*");
		CHECK(ServiceTests::hasNoErrors());
		REQUIRE(ServiceTests::hasOneMessage());
		CHECK(readFileCount(ServiceTests::get(0)) == Filesystem::MaxFoundFiles);

		ServiceTests::reset();
		std::ofstream("st23/file" + std::to_string(Filesystem::MaxFoundFiles)).close();
		requestFindFiles(repo.c_str(), "file*");
		CHECK(ServiceTests::countErrors() == expectedErrors);
		CHECK(ServiceTests::thrownError(ErrorHandler::ObjectsDoNotFitInReport));
		REQUIRE(ServiceTests::hasOneMessage());
		CHECK(ServiceTests::get(0).messageType == RequestVerificationService::MessageType::FailedStartOfExecution);
	}

	SECTION("Found paths don't fit in one report") {
		constexpr size_t fileNameSize = 100;
		const std::string fileName(fileNameSize, 'f');
		size_t pathSize = 0;
		for (char index = 'a'; index < static_cast<char>('a' + Filesystem::MaxFoundFiles); index++) {
			const std::string path = std::string("st23/") + index + fileName;
			std::ofstream(path).close();
			pathSize = path.size();
		}
		REQUIRE(Filesystem::MaxFoundFiles * (sizeof(uint16_t) + pathSize) >= ECSSMaxMessageSize);

		requestFindFiles(repo.c_str(), "*");
		CHECK(ServiceTests::countErrors() == expectedErrors);
		CHECK(ServiceTests::thrownError(ErrorHandler::ObjectsDoNotFitInReport));
		REQUIRE(ServiceTests::hasOneMessage());
		CHECK(ServiceTests::get(0).messageType == RequestVerificationService::MessageType::FailedStartOfExecution);
	}

	SECTION("Found paths that fill the report") {
		const String<ECSSTCRequestStringSize> searchPattern = "*";
		const std::string directory = "st23/";
		constexpr size_t fileCount = 8;
		static_assert(fileCount <= Filesystem::MaxFoundFiles);
		const size_t headerSize = sizeof(uint16_t) + repo.size() + sizeof(uint16_t) + searchPattern.size() + sizeof(uint8_t);
		const size_t largestReportSize = ECSSMaxMessageSize - 1;
		const size_t namesSize = largestReportSize - headerSize - fileCount * (sizeof(uint16_t) + ServiceTests::toFullPath(directory).size());
		const size_t nameSize = (namesSize + fileCount - 1) / fileCount;
		std::string lastPath;
		for (size_t file = 0; file < fileCount; file++) {
			const size_t size = (file + 1 < fileCount) ? nameSize : namesSize - nameSize * (fileCount - 1);
			lastPath = directory + static_cast<char>('a' + file) + std::string(size - 1, 'f');
			std::ofstream(lastPath).close();
		}

		requestFindFiles(repo.c_str(), searchPattern.c_str());
		CHECK(ServiceTests::hasNoErrors());
		REQUIRE(ServiceTests::hasOneMessage());
		CHECK(ServiceTests::get(0).messageType == FileManagementService::MessageType::FoundFilesReport);
		CHECK(ServiceTests::get(0).dataSize == largestReportSize);

		ServiceTests::reset();
		fs::rename(lastPath, lastPath + "f");
		requestFindFiles(repo.c_str(), searchPattern.c_str());
		CHECK(ServiceTests::countErrors() == expectedErrors);
		CHECK(ServiceTests::thrownError(ErrorHandler::ObjectsDoNotFitInReport));
	}

	fs::remove_all(repo.c_str());
}

TEST_CASE("Create a directory TC[23,9]", "[service][st23]") {
	fs::create_directories("st23");

	SECTION("Good scenario") {
		Message message(FileManagementService::ServiceType, FileManagementService::MessageType::CreateDirectory, Message::TC, 0);
		String<ECSSTCRequestStringSize> repo1 = "st23";
		String<ECSSTCRequestStringSize> directory1 = "create_directory_1";
		message.appendOctetString(repo1);
		message.appendOctetString(directory1);

		MessageParser::execute(message);
		CHECK(ServiceTests::countErrors() == 0);
		CHECK(fs::exists("st23/create_directory_1"));
	}

	SECTION("Repository name has a wildcard") {
		Message message5(FileManagementService::ServiceType, FileManagementService::MessageType::CreateDirectory, Message::TC,
		                 0);
		String<ECSSTCRequestStringSize> repo5 = "test1*";
		String<ECSSTCRequestStringSize> file5 = "test2";
		message5.appendOctetString(repo5);
		message5.appendOctetString(file5);

		MessageParser::execute(message5);
		CHECK(ServiceTests::countErrors() == 1);
		CHECK(ServiceTests::thrownError(ErrorHandler::UnexpectedWildcard));
	}

	SECTION("The repository path leads to a file instead of a directory") {
		std::ofstream file("st23/create_file_2");
		file.close();
		Message message6(FileManagementService::ServiceType, FileManagementService::MessageType::CreateDirectory, Message::TC,
		                 0);
		String<ECSSTCRequestStringSize> repo6 = "st23/create_file_2";
		String<ECSSTCRequestStringSize> file6 = "test3";
		message6.appendOctetString(repo6);
		message6.appendOctetString(file6);

		MessageParser::execute(message6);
		CHECK(ServiceTests::countErrors() == 1);
		CHECK(ServiceTests::thrownError(ErrorHandler::RepositoryPathLeadsToFile));
	}

	SECTION("Directory name has a wildcard") {
		Message message10(FileManagementService::ServiceType, FileManagementService::MessageType::CreateDirectory, Message::TC,
		                  0);
		String<1024> repo10 = "test1";
		String<1024> directory10 = "test2*";
		message10.appendOctetString(repo10);
		message10.appendOctetString(directory10);

		MessageParser::execute(message10);
		CHECK(ServiceTests::countErrors() == 1);
		CHECK(ServiceTests::thrownError(ErrorHandler::UnexpectedWildcard));
	}

	SECTION("File already exists") {
		fs::create_directories("st23/create_directory_1");
		Message message11(FileManagementService::ServiceType, FileManagementService::MessageType::CreateDirectory, Message::TC,
		                  0);
		String<ECSSTCRequestStringSize> repo11 = "st23";
		String<ECSSTCRequestStringSize> directory11 = "create_directory_1";
		message11.appendOctetString(repo11);
		message11.appendOctetString(directory11);

		MessageParser::execute(message11);
		CHECK(ServiceTests::countErrors() == 1);
		CHECK(ServiceTests::thrownError(ErrorHandler::DirectoryAlreadyExists));
	}

	fs::remove_all("st23");
}

TEST_CASE("Delete a directory TC[23,10]", "[service][st23]") {
	fs::create_directories("st23/directory_to_remove_1");

	SECTION("Good scenario") {
		Message message(FileManagementService::ServiceType, FileManagementService::MessageType::DeleteDirectory, Message::TC, 0);
		String<ECSSTCRequestStringSize> repo1 = "st23";
		String<ECSSTCRequestStringSize> directory1 = "directory_to_remove_1";
		message.appendOctetString(repo1);
		message.appendOctetString(directory1);

		MessageParser::execute(message);
		CHECK(ServiceTests::countErrors() == 0);
		CHECK(fs::exists("st23/directory_to_remove_1") == false);
	}

	SECTION("An empty file is not a directory") {
		std::ofstream("st23/empty").close();
		Message request(FileManagementService::ServiceType, FileManagementService::DeleteDirectory, Message::TC, 0);
		request.appendOctetString(Filesystem::ObjectPath("st23"));
		request.appendOctetString(Filesystem::ObjectPath("empty"));
		MessageParser::execute(request);

		CHECK(ServiceTests::thrownError(ErrorHandler::ObjectDoesNotExist));
		CHECK(fs::is_regular_file("st23/empty"));
	}

	SECTION("Directory does not exist") {
		fs::remove("st23/directory_to_remove_1");
		Message message2(FileManagementService::ServiceType, FileManagementService::MessageType::DeleteDirectory, Message::TC,
		                 0);
		String<ECSSTCRequestStringSize> repo2 = "st23";
		String<ECSSTCRequestStringSize> directory2 = "directory_to_remove_1";
		message2.appendOctetString(repo2);
		message2.appendOctetString(directory2);

		MessageParser::execute(message2);
		CHECK(ServiceTests::countErrors() == 1);
		CHECK(ServiceTests::thrownError(ErrorHandler::ObjectDoesNotExist));
	}

	SECTION("Repository name has a wildcard") {
		Message message4(FileManagementService::ServiceType, FileManagementService::MessageType::DeleteDirectory, Message::TC,
		                 0);
		String<ECSSTCRequestStringSize> repo4 = "test1*";
		String<ECSSTCRequestStringSize> file4 = "test2";
		message4.appendOctetString(repo4);
		message4.appendOctetString(file4);

		MessageParser::execute(message4);
		CHECK(ServiceTests::countErrors() == 1);
		CHECK(ServiceTests::thrownError(ErrorHandler::UnexpectedWildcard));
	}

	SECTION("Directory name has a wildcard") {
		Message message5(FileManagementService::ServiceType, FileManagementService::MessageType::DeleteDirectory, Message::TC,
		                 0);
		String<1024> repo5 = "test1";
		String<1024> directory5 = "test2*";
		message5.appendOctetString(repo5);
		message5.appendOctetString(directory5);

		MessageParser::execute(message5);
		CHECK(ServiceTests::countErrors() == 1);
		CHECK(ServiceTests::thrownError(ErrorHandler::UnexpectedWildcard));
	}

	SECTION("Object's repository is a file, so it cannot be removed with this TC") {
		std::ofstream fileAsRepository("st23/file");
		fileAsRepository.close();
		Message message9(FileManagementService::ServiceType, FileManagementService::MessageType::DeleteDirectory, Message::TC,
		                 0);
		String<ECSSTCRequestStringSize> repo9 = "st23/file";
		String<ECSSTCRequestStringSize> directory9 = "test4";
		message9.appendOctetString(repo9);
		message9.appendOctetString(directory9);

		MessageParser::execute(message9);
		CHECK(ServiceTests::countErrors() == 1);
		CHECK(ServiceTests::thrownError(ErrorHandler::RepositoryPathLeadsToFile));
	}

	SECTION("Object's repository is a file, so it cannot be removed with this TC") {
		fs::create_directories("st23/directory_to_remove_2");
		std::ofstream fileAsRepository2("st23/directory_to_remove_2/file");
		fileAsRepository2.close();
		Message message10(FileManagementService::ServiceType, FileManagementService::MessageType::DeleteDirectory, Message::TC,
		                  0);
		String<ECSSTCRequestStringSize> repo10 = "st23";
		String<ECSSTCRequestStringSize> directory10 = "directory_to_remove_2";
		message10.appendOctetString(repo10);
		message10.appendOctetString(directory10);

		MessageParser::execute(message10);
		CHECK(ServiceTests::countErrors() == 1);
		CHECK(ServiceTests::thrownError(ErrorHandler::AttemptedDeleteNonEmptyDirectory));
	}

	fs::remove_all("st23");
}

static void requestRenameDirectory(const char* repositoryPath, const char* directoryName, const char* newDirectoryName) {
	Message request(FileManagementService::ServiceType, FileManagementService::MessageType::RenameDirectory, Message::TC, 0);
	request.appendOctetString(Filesystem::ObjectPath(repositoryPath));
	request.appendOctetString(Filesystem::ObjectPath(directoryName));
	request.appendOctetString(Filesystem::ObjectPath(newDirectoryName));
	MessageParser::execute(request);
}

TEST_CASE("Rename a directory TC[23,11]", "[service][st23]") {
	constexpr int expectedErrors = 1;
	fs::create_directories("st23/directory_to_rename");

	SECTION("Good scenario") {
		std::ofstream("st23/directory_to_rename/file").close();
		fs::create_directory("st23/directory_to_rename/inner");

		requestRenameDirectory("st23", "directory_to_rename", "newDirectory");
		CHECK(ServiceTests::hasNoErrors());
		CHECK(fs::exists("st23/directory_to_rename") == false);
		CHECK(fs::exists("st23/newDirectory") == true);
		CHECK(fs::is_regular_file("st23/newDirectory/file"));
		CHECK(fs::is_directory("st23/newDirectory/inner"));
	}

	SECTION("Directory does not exist") {
		requestRenameDirectory("st23", "directory_to_rename_1", "newDirectory");
		CHECK(ServiceTests::countErrors() == expectedErrors);
		CHECK(ServiceTests::thrownError(ErrorHandler::ObjectPathIsInvalid));
	}

	SECTION("Repository name has a wildcard") {
		requestRenameDirectory("test1*", "test2", "newDirectory");
		CHECK(ServiceTests::countErrors() == expectedErrors);
		CHECK(ServiceTests::thrownError(ErrorHandler::UnexpectedWildcard));
	}

	SECTION("Old directory name has a wildcard") {
		requestRenameDirectory("test1", "test2*", "newDirectory");
		CHECK(ServiceTests::countErrors() == expectedErrors);
		CHECK(ServiceTests::thrownError(ErrorHandler::UnexpectedWildcard));
	}

	SECTION("New directory name has a wildcard") {
		requestRenameDirectory("test1", "test2", "newDirect*ry");
		CHECK(ServiceTests::countErrors() == expectedErrors);
		CHECK(ServiceTests::thrownError(ErrorHandler::UnexpectedWildcard));
	}

	SECTION("Object's repository is a file, so it cannot be renamed with this TC") {
		std::ofstream fileAsRepository("st23/file");
		fileAsRepository.close();
		requestRenameDirectory("st23/file", "test4", "newDirectory");
		CHECK(ServiceTests::countErrors() == expectedErrors);
		CHECK(ServiceTests::thrownError(ErrorHandler::RepositoryPathLeadsToFile));
	}

	SECTION("The directory contains a locked file") {
		std::ofstream fileAsRepository("st23/directory_to_rename/file");
		fileAsRepository.close();
		REQUIRE(Filesystem::lockFile(ServiceTests::toFullPath("st23/directory_to_rename/file")).has_value());
		requestRenameDirectory("st23", "directory_to_rename", "newDirectory");
		CHECK(ServiceTests::countErrors() == expectedErrors);
		CHECK(ServiceTests::thrownError(ErrorHandler::AttemptedRenameOnDirectoryThatContainsLockedFile));
		CHECK(fs::is_directory("st23/directory_to_rename"));
		CHECK_FALSE(fs::exists("st23/newDirectory"));
	}

	SECTION("A sub-directory contains a locked file") {
		fs::create_directory("st23/directory_to_rename/inner");
		std::ofstream("st23/directory_to_rename/inner/file").close();
		REQUIRE(Filesystem::lockFile(ServiceTests::toFullPath("st23/directory_to_rename/inner/file")).has_value());

		requestRenameDirectory("st23", "directory_to_rename", "newDirectory");
		CHECK(ServiceTests::countErrors() == expectedErrors);
		CHECK(ServiceTests::thrownError(ErrorHandler::AttemptedRenameOnDirectoryThatContainsLockedFile));
		CHECK(fs::is_directory("st23/directory_to_rename"));
		CHECK_FALSE(fs::exists("st23/newDirectory"));
	}

	SECTION("Old directory name leads to a file") {
		std::ofstream fileToRename("st23/file_to_rename");
		fileToRename << "data";
		fileToRename.close();
		requestRenameDirectory("st23", "file_to_rename", "newDirectory");
		CHECK(ServiceTests::countErrors() == expectedErrors);
		CHECK(ServiceTests::thrownError(ErrorHandler::ObjectPathIsInvalid));
		CHECK(fs::is_regular_file("st23/file_to_rename"));
		CHECK_FALSE(fs::exists("st23/newDirectory"));
	}

	SECTION("New directory name is a path") {
		fs::create_directories("st23/nested");
		requestRenameDirectory("st23", "directory_to_rename", "nested/newDirectory");
		CHECK(ServiceTests::countErrors() == expectedErrors);
		CHECK(ServiceTests::thrownError(ErrorHandler::ObjectPathIsInvalid));
		CHECK(fs::is_directory("st23/directory_to_rename"));
		CHECK_FALSE(fs::exists("st23/nested/newDirectory"));
	}

	SECTION("New directory name refers to the parent directory") {
		requestRenameDirectory("st23", "directory_to_rename", "..");
		CHECK(ServiceTests::countErrors() == expectedErrors);
		CHECK(ServiceTests::thrownError(ErrorHandler::ObjectPathIsInvalid));
		CHECK(fs::is_directory("st23/directory_to_rename"));
	}

	SECTION("New directory name is taken") {
		fs::create_directories("st23/existingDirectory");
		requestRenameDirectory("st23", "directory_to_rename", "existingDirectory");
		CHECK(ServiceTests::countErrors() == expectedErrors);
		CHECK(ServiceTests::thrownError(ErrorHandler::ObjectPathIsInvalid));
		CHECK(fs::is_directory("st23/directory_to_rename"));
		CHECK(fs::is_directory("st23/existingDirectory"));
	}

	SECTION("New directory name is taken by a file") {
		std::ofstream("st23/existingFile").close();
		requestRenameDirectory("st23", "directory_to_rename", "existingFile");
		CHECK(ServiceTests::countErrors() == expectedErrors);
		CHECK(ServiceTests::thrownError(ErrorHandler::ObjectPathIsInvalid));
		CHECK(fs::is_directory("st23/directory_to_rename"));
		CHECK(fs::is_regular_file("st23/existingFile"));
	}

	SECTION("A path inside the directory is too long to check for locks") {
		constexpr size_t nameSize = 150;
		const std::string longName(nameSize, 'd');
		const std::string longPath = "st23/directory_to_rename/" + longName + "/" + longName;
		REQUIRE(longPath.size() > Filesystem::FullPathSize);
		fs::create_directories(longPath);
		requestRenameDirectory("st23", "directory_to_rename", "newDirectory");
		CHECK(ServiceTests::countErrors() == expectedErrors);
		CHECK(ServiceTests::thrownError(ErrorHandler::UnknownExecutionCompletionError));
		CHECK(fs::is_directory("st23/directory_to_rename"));
	}

	SECTION("Old directory name is a path") {
		fs::create_directories("st23/directory_to_rename/inner");
		requestRenameDirectory("st23", "directory_to_rename/inner", "newDirectory");
		CHECK(ServiceTests::countErrors() == expectedErrors);
		CHECK(ServiceTests::thrownError(ErrorHandler::ObjectPathIsInvalid));
		CHECK(fs::is_directory("st23/directory_to_rename/inner"));
		CHECK_FALSE(fs::exists("st23/directory_to_rename/newDirectory"));
	}

	SECTION("Old directory name is empty, '.' or '..'") {
		const char* oldDirectoryName = GENERATE("", ".", "..");
		requestRenameDirectory("st23", oldDirectoryName, "newDirectory");
		CHECK(ServiceTests::countErrors() == expectedErrors);
		CHECK(ServiceTests::thrownError(ErrorHandler::ObjectPathIsInvalid));
		CHECK(fs::is_directory("st23/directory_to_rename"));
		CHECK_FALSE(fs::exists("st23/newDirectory"));
	}

	fs::remove_all("st23");
}

static void requestRepositorySummary(const char* repositoryPath) {
	Message request(FileManagementService::ServiceType, FileManagementService::MessageType::ReportSummaryDirectory, Message::TC, 0);
	request.appendOctetString(Filesystem::ObjectPath(repositoryPath));
	MessageParser::execute(request);
}

constexpr uint8_t FileObjectType = 0;
constexpr uint8_t DirectoryObjectType = 1;

TEST_CASE("Summary-report the content of a repository TC[23,12]", "[service][st23]") {
	constexpr int expectedErrors = 1;
	const String<ECSSTCRequestStringSize> repo = "st23/directory";
	fs::create_directories(repo.c_str());

	SECTION("Repository does not exist") {
		requestRepositorySummary("st23/test");
		CHECK(ServiceTests::countErrors() == expectedErrors);
		CHECK(ServiceTests::thrownError(ErrorHandler::ExecutionStartErrorType::ObjectPathIsInvalid));
	}

	SECTION("Repository leads to a file") {
		std::ofstream("st23/file").close();
		requestRepositorySummary("st23/file");
		CHECK(ServiceTests::countErrors() == expectedErrors);
		CHECK(ServiceTests::thrownError(ErrorHandler::RepositoryPathLeadsToFile));
	}

	SECTION("Repository has a wildcard") {
		requestRepositorySummary("st23/test2*");
		CHECK(ServiceTests::countErrors() == expectedErrors);
		CHECK(ServiceTests::thrownError(ErrorHandler::UnexpectedWildcard));
	}

	SECTION("Repository is empty") {
		constexpr uint8_t expectedObjects = 0;
		const char* repositoryPath = GENERATE("st23/directory", "/st23/directory/", "//st23///directory//");

		requestRepositorySummary(repositoryPath);
		CHECK(ServiceTests::hasNoErrors());
		REQUIRE(ServiceTests::hasOneMessage());
		Message report = ServiceTests::get(0);
		CHECK(report.messageType == FileManagementService::MessageType::SummaryDirectoryReport);
		CHECK(readReportedPath(report) == repo.c_str());
		CHECK(report.readUint8() == expectedObjects);
		CHECK(report.readPosition == report.dataSize);
	}

	SECTION("Object name fills an object path") {
		constexpr uint8_t expectedObjects = 1;
		const std::string objectName(Filesystem::ObjectPathSize, 'f');
		const std::string objectPath = "st23/directory/" + objectName;
		std::ofstream(objectPath).close();

		requestRepositorySummary(repo.c_str());
		CHECK(ServiceTests::hasNoErrors());
		REQUIRE(ServiceTests::hasOneMessage());
		Message report = ServiceTests::get(0);
		CHECK(readReportedPath(report) == repo.c_str());
		CHECK(report.readUint8() == expectedObjects);
		CHECK(report.readUint8() == FileObjectType);
		CHECK(readReportedPath(report) == objectName.c_str());

		ServiceTests::reset();
		fs::rename(objectPath, objectPath + "f");
		requestRepositorySummary(repo.c_str());
		CHECK(ServiceTests::countErrors() == expectedErrors);
		CHECK(ServiceTests::thrownError(ErrorHandler::UnknownExecutionCompletionError));
		REQUIRE(ServiceTests::hasOneMessage());
		CHECK(ServiceTests::get(0).messageType == RequestVerificationService::MessageType::FailedCompletionOfExecution);
	}

	fs::remove_all("st23");
}

TEST_CASE("Repository content summary report TM[23,13]", "[service][st23]") {
	const String<ECSSTCRequestStringSize> repo = "st23/directory";
	const std::map<std::string, uint8_t> expectedObjects = {
	    {"directory2", DirectoryObjectType},
	    {"file1", FileObjectType},
	    {"file2", FileObjectType}};
	fs::create_directories("st23/directory/directory2");
	std::ofstream("st23/directory/file1").close();
	std::ofstream("st23/directory/file2").close();
	std::ofstream("st23/directory/directory2/file3").close();

	requestRepositorySummary(repo.c_str());
	CHECK(ServiceTests::hasNoErrors());
	REQUIRE(ServiceTests::hasOneMessage());

	Message report = ServiceTests::get(0);
	CHECK(report.messageType == FileManagementService::MessageType::SummaryDirectoryReport);
	CHECK(readReportedPath(report) == repo.c_str());
	REQUIRE(report.readUint8() == expectedObjects.size());
	std::map<std::string, uint8_t> reportedObjects;
	for (size_t object = 0; object < expectedObjects.size(); object++) {
		const uint8_t objectType = report.readUint8();
		reportedObjects[std::string(readReportedPath(report))] = objectType;
	}
	CHECK(reportedObjects == expectedObjects);
	CHECK(report.readPosition == report.dataSize);

	fs::remove_all("st23");
}

TEST_CASE("A directory summary returns the listing or a filesystem error", "[service][st23]") {
	const Filesystem::Path path("/st23/directory");
	fs::create_directories("st23/directory");

	SECTION("An empty directory returns an empty summary") {
		const auto result = Filesystem::reportDirectorySummary(path);
		REQUIRE(result.has_value());
		CHECK(result.value().notifications.empty());
		CHECK_FALSE(result.value().isTruncated);
	}

	SECTION("A directory that cannot be opened reports a filesystem error") {
		fs::remove("st23/directory");
		fs::create_directory_symlink("directory", "st23/directory");
		const auto result = Filesystem::reportDirectorySummary(path);
		REQUIRE_FALSE(result.has_value());
		CHECK(result.error() == Filesystem::Error::UnknownError);

		Filesystem::FoundFiles foundFiles;
		const auto error = Filesystem::findFiles(path, Filesystem::ObjectPath("*"), foundFiles);
		REQUIRE(error.has_value());
		CHECK(*error == Filesystem::Error::UnknownError);
	}

	SECTION("A missing directory returns an error") {
		fs::remove("st23/directory");
		const auto result = Filesystem::reportDirectorySummary(path);
		REQUIRE_FALSE(result.has_value());
		CHECK(result.error() == Filesystem::Error::DirectoryDoesNotExist);
	}

	fs::remove_all("st23");
}

TEST_CASE("Summary-report beyond the report limits TC[23,12]", "[service][st23]") {
	constexpr int expectedErrors = 1;
	const String<ECSSTCRequestStringSize> repo = "st23/directory";
	fs::create_directories("st23/directory");

	SECTION("Objects that fill the filesystem's list") {
		for (size_t file = 0; file < Filesystem::MaxDirectoryNotifications; file++) {
			std::ofstream("st23/directory/file" + std::to_string(file)).close();
		}

		requestRepositorySummary(repo.c_str());
		CHECK(ServiceTests::hasNoErrors());
		REQUIRE(ServiceTests::hasOneMessage());
		Message report = ServiceTests::get(0);
		readReportedPath(report);
		CHECK(report.readUint8() == Filesystem::MaxDirectoryNotifications);

		ServiceTests::reset();
		std::ofstream("st23/directory/file" + std::to_string(Filesystem::MaxDirectoryNotifications)).close();
		requestRepositorySummary(repo.c_str());
		CHECK(ServiceTests::countErrors() == expectedErrors);
		CHECK(ServiceTests::thrownError(ErrorHandler::ObjectsDoNotFitInReport));
		REQUIRE(ServiceTests::hasOneMessage());
		CHECK(ServiceTests::get(0).messageType == RequestVerificationService::MessageType::FailedStartOfExecution);
	}

	SECTION("Objects don't fit in one report") {
		constexpr size_t fileNameSize = 60;
		constexpr size_t firstFileIndex = 10;
		const std::string fileName(fileNameSize, 'f');
		size_t objectNameSize = 0;
		for (size_t file = firstFileIndex; file < firstFileIndex + Filesystem::MaxDirectoryNotifications; file++) {
			const std::string objectName = std::to_string(file) + fileName;
			std::ofstream("st23/directory/" + objectName).close();
			objectNameSize = objectName.size();
		}
		const size_t objectSize = sizeof(Filesystem::NodeType) + sizeof(uint16_t) + objectNameSize;
		REQUIRE(Filesystem::MaxDirectoryNotifications * objectSize >= ECSSMaxMessageSize);

		requestRepositorySummary(repo.c_str());
		CHECK(ServiceTests::countErrors() == expectedErrors);
		CHECK(ServiceTests::thrownError(ErrorHandler::ObjectsDoNotFitInReport));
		REQUIRE(ServiceTests::hasOneMessage());
		CHECK(ServiceTests::get(0).messageType == RequestVerificationService::MessageType::FailedStartOfExecution);
	}

	SECTION("Objects that fill the report") {
		const std::string directory = "st23/directory/";
		constexpr size_t objectCount = 8;
		static_assert(objectCount <= Filesystem::MaxDirectoryNotifications);
		const size_t headerSize = sizeof(uint16_t) + repo.size() + sizeof(uint8_t);
		const size_t largestReportSize = ECSSMaxMessageSize - 1;
		const size_t namesSize = largestReportSize - headerSize - objectCount * (sizeof(Filesystem::NodeType) + sizeof(uint16_t));
		const size_t nameSize = (namesSize + objectCount - 1) / objectCount;
		REQUIRE(nameSize < Filesystem::ObjectPathSize);
		std::string lastPath;
		for (size_t object = 0; object < objectCount; object++) {
			const size_t size = (object + 1 < objectCount) ? nameSize : namesSize - nameSize * (objectCount - 1);
			lastPath = directory + static_cast<char>('a' + object) + std::string(size - 1, 'f');
			std::ofstream(lastPath).close();
		}

		requestRepositorySummary(repo.c_str());
		CHECK(ServiceTests::hasNoErrors());
		REQUIRE(ServiceTests::hasOneMessage());
		CHECK(ServiceTests::get(0).messageType == FileManagementService::MessageType::SummaryDirectoryReport);
		CHECK(ServiceTests::get(0).dataSize == largestReportSize);

		ServiceTests::reset();
		fs::rename(lastPath, lastPath + "f");
		requestRepositorySummary(repo.c_str());
		CHECK(ServiceTests::countErrors() == expectedErrors);
		CHECK(ServiceTests::thrownError(ErrorHandler::ObjectsDoNotFitInReport));
	}

	fs::remove_all("st23");
}

static constexpr const char* SourceRepository = "st23/source";
static constexpr const char* TargetRepository = "st23/destination";
static constexpr const char* CopiedFileName = "file";
static constexpr const char* SourceFilePath = "st23/source/file";
static constexpr const char* TargetFilePath = "st23/destination/file";
static constexpr const char* CopiedFileContents = "data";

static constexpr FileCopyOperationId OperationId = 1;
static constexpr FileCopyOperationId SecondOperationId = 2;
static constexpr FileCopyOperationId ThirdOperationId = 3;
static constexpr FileCopyOperationId UnknownOperationId = 4;

static constexpr ApplicationProcessId CopyRequestApplicationId = 5;

static void createCopiedFile(const std::string& contents = CopiedFileContents) {
	fs::remove_all("st23");
	fs::remove_all("remote");
	fs::create_directories(SourceRepository);
	fs::create_directories(TargetRepository);
	std::ofstream(SourceFilePath) << contents;
}

static Message createFileCopyRequest(FileManagementService::MessageType messageType, FileCopyOperationId operationId,
                                     const char* sourceRepository, const char* sourceFileName,
                                     const char* targetRepository, const char* targetFileName) {
	Message request(FileManagementService::ServiceType, messageType, Message::TC, CopyRequestApplicationId);
	request.acknowledgementFlags = Message::AcknowledgeCompletion;
	request.append<FileCopyOperationId>(operationId);
	request.appendOctetString(Filesystem::ObjectPath(sourceRepository));
	request.appendOctetString(Filesystem::ObjectPath(sourceFileName));
	request.appendOctetString(Filesystem::ObjectPath(targetRepository));
	request.appendOctetString(Filesystem::ObjectPath(targetFileName));
	return request;
}

static void requestFileCopyOperation(FileManagementService::MessageType messageType, FileCopyOperationId operationId,
                                     const char* sourceRepository = SourceRepository,
                                     const char* sourceFileName = CopiedFileName,
                                     const char* targetRepository = TargetRepository,
                                     const char* targetFileName = CopiedFileName) {
	Message request = createFileCopyRequest(messageType, operationId, sourceRepository, sourceFileName,
	                                        targetRepository, targetFileName);
	MessageParser::execute(request);
}

static uint32_t readRequestApplicationId(Message report) {
	report.readBits(RequestVerificationService::CCSDSPacketVersionBits + RequestVerificationService::PacketTypeBits +
	                RequestVerificationService::SecondaryHeaderFlagBits);
	return report.readEnumerated(RequestVerificationService::ApplicationIdBits);
}

static Message createOperationIdRequest(FileManagementService::MessageType messageType,
                                        std::initializer_list<FileCopyOperationId> operationIds) {
	Message request(FileManagementService::ServiceType, messageType, Message::TC, 0);
	request.appendUint8(static_cast<uint8_t>(operationIds.size()));
	for (const FileCopyOperationId operationId: operationIds) {
		request.append<FileCopyOperationId>(operationId);
	}
	return request;
}

static void requestFileCopyOperations(FileManagementService::MessageType messageType,
                                      std::initializer_list<FileCopyOperationId> operationIds) {
	Message request = createOperationIdRequest(messageType, operationIds);
	MessageParser::execute(request);
}

static void requestFileCopyOperationsInPath(FileManagementService::MessageType messageType, const char* repositoryPath) {
	Message request(FileManagementService::ServiceType, messageType, Message::TC, 0);
	request.appendOctetString(Filesystem::ObjectPath(repositoryPath));
	MessageParser::execute(request);
}

static FileManagementService::FileCopyOperation& registerFileCopyOperation(FileCopyOperationId operationId,
                                                                           FileManagementService::FileCopyOperation::State state,
                                                                           const char* sourcePath = SourceFilePath,
                                                                           const char* targetPath = TargetFilePath) {
	Message request(FileManagementService::ServiceType, FileManagementService::MessageType::CopyFile, Message::TC, 0);
	request.acknowledgementFlags = Message::AcknowledgeCompletion;
	REQUIRE(Services.fileManagement.addFileCopyOperation(operationId, ServiceTests::toFullPath(sourcePath), ServiceTests::toFullPath(targetPath), FileManagementService::FileCopyOperation::Type::COPY, request).has_value());
	auto* operation = Services.fileManagement.findFileCopyOperation(operationId);
	REQUIRE(operation != nullptr);
	if (state != FileManagementService::FileCopyOperation::State::PENDING) {
		REQUIRE(operation->setState(state));
	}
	return *operation;
}

TEST_CASE("Reject a truncated TC[23,14] or TC[23,15] before registering the operation", "[service][st23]") {
	using Type = FileManagementService::MessageType;
	ServiceTests::reset();
	createCopiedFile();

	const auto type = GENERATE(Type::CopyFile, Type::MoveFile);
	Message request = createFileCopyRequest(type, OperationId, SourceRepository, CopiedFileName,
	                                        TargetRepository, CopiedFileName);

	checkTruncatedRequest(request);
	CHECK(Services.fileManagement.findFileCopyOperation(OperationId) == nullptr);
	CHECK(fs::exists(SourceFilePath));
	CHECK_FALSE(fs::exists(TargetFilePath));
	fs::remove_all("st23");
}

TEST_CASE("The acknowledgement flags of TC[23,14] and TC[23,15] select TM[1,7]", "[service][st23]") {
	using Type = FileManagementService::MessageType;
	constexpr int allFlags = 0b1111;
	constexpr uint8_t singleInstruction = 1;
	constexpr SequenceCount requestSequenceCount = 77;
	ServiceTests::reset();
	createCopiedFile();

	const auto type = GENERATE(Type::CopyFile, Type::MoveFile);
	const auto [flags, reportCount] = GENERATE(table<int, uint64_t>({
	    {0b0000, 0},
	    {0b0111, 0},
	    {0b1000, 1},
	    {0b1111, 1}}));
	CAPTURE(type, flags);
	const int otherFlags = flags ^ allFlags;
	Message request = createFileCopyRequest(type, OperationId, SourceRepository, CopiedFileName,
	                                        TargetRepository, CopiedFileName);
	request.applicationId = ApplicationId;
	request.packetSequenceCount = requestSequenceCount;
	request.acknowledgementFlags = flags;
	const String<CCSDSMaxMessageSize> packet = MessageParser::compose(request);

	const auto checkReports = [&request, expectedCount = reportCount]() {
		Filesystem::runFileCopyTask();
		CHECK(ServiceTests::hasNoErrors());
		CHECK(fs::exists(TargetFilePath));
		REQUIRE(ServiceTests::count() == expectedCount);
		if (expectedCount != 0) {
			CHECK(ServiceTests::get(0).messageType == RequestVerificationService::MessageType::SuccessfulCompletionOfExecution);
			CHECK(ServiceTests::isVerificationReportOf(ServiceTests::get(0), request));
		}
	};

	SECTION("The ground sends the request") {
		Message receivedRequest = MessageParser::parse({reinterpret_cast<const uint8_t*>(packet.data()), packet.size()});
		MessageParser::execute(receivedRequest);
		checkReports();
	}

	SECTION("ST[11] releases the request") {
		const Time::DefaultCUC releaseTime = TimeGetter::getCurrentTimeDefaultCUC() + std::chrono::seconds(100);
		Message insertRequest(TimeBasedSchedulingService::ServiceType, TimeBasedSchedulingService::MessageType::InsertActivities, Message::TC, ApplicationId);
		insertRequest.acknowledgementFlags = otherFlags;
		insertRequest.appendUint16(singleInstruction);
		insertRequest.appendDefaultCUCTimeStamp(releaseTime);
		insertRequest.appendString(packet);
		MessageParser::execute(insertRequest);

		Message enableRequest(TimeBasedSchedulingService::ServiceType, TimeBasedSchedulingService::MessageType::EnableTimeBasedScheduleExecutionFunction, Message::TC, ApplicationId);
		MessageParser::execute(enableRequest);
		Services.timeBasedScheduling.executeScheduledActivity(releaseTime);
		checkReports();
	}

	SECTION("ST[19] releases the request") {
		constexpr EventDefinitionId eventDefinitionId = 1;
		Message addRequest(EventActionService::ServiceType, EventActionService::MessageType::AddEventAction, Message::TC, ApplicationId);
		addRequest.acknowledgementFlags = otherFlags;
		addRequest.appendUint8(singleInstruction);
		addRequest.append<ApplicationProcessId>(ApplicationId);
		addRequest.append<EventDefinitionId>(eventDefinitionId);
		addRequest.appendString(packet);
		MessageParser::execute(addRequest);

		Message enableRequest(EventActionService::ServiceType, EventActionService::MessageType::EnableEventAction, Message::TC, ApplicationId);
		enableRequest.appendUint8(singleInstruction);
		enableRequest.append<ApplicationProcessId>(ApplicationId);
		enableRequest.append<EventDefinitionId>(eventDefinitionId);
		MessageParser::execute(enableRequest);
		Services.eventAction.executeAction(eventDefinitionId);
		checkReports();
	}

	fs::remove_all("st23");
}

TEST_CASE("A failed TC[23,14] or TC[23,15] sends TM[1,8] for any acknowledgement flags", "[service][st23]") {
	using Type = FileManagementService::MessageType;
	ServiceTests::reset();
	createCopiedFile();
	std::ofstream(TargetFilePath) << CopiedFileContents;

	const auto type = GENERATE(Type::CopyFile, Type::MoveFile);
	Message request = createFileCopyRequest(type, OperationId, SourceRepository, CopiedFileName,
	                                        TargetRepository, CopiedFileName);
	request.acknowledgementFlags = GENERATE(0b0000, 0b1111);
	MessageParser::execute(request);
	Filesystem::runFileCopyTask();
	CHECK(ServiceTests::thrownError(ErrorHandler::ExecutionCompletionErrorType::DestinationFileAlreadyExists));
	REQUIRE(ServiceTests::hasOneMessage());
	CHECK(ServiceTests::get(0).messageType == RequestVerificationService::MessageType::FailedCompletionOfExecution);
	CHECK(ServiceTests::isVerificationReportOf(ServiceTests::get(0), request));

	fs::remove_all("st23");
}

TEST_CASE("Copy a file TC[23,14]", "[service][st23]") {
	constexpr int expectedErrors = 1;
	ServiceTests::reset();
	createCopiedFile();

	SECTION("The file is copied") {
		const auto [source, target] = GENERATE(table<const char*, const char*>({
		    {SourceRepository, TargetRepository},
		    {"/st23//source/", "//st23///destination//"}}));
		requestFileCopyOperation(FileManagementService::MessageType::CopyFile, OperationId, source, CopiedFileName,
		                         target);
		CHECK(ServiceTests::hasNoErrors());
		const auto* operation = Services.fileManagement.findFileCopyOperation(OperationId);
		REQUIRE(operation != nullptr);
		CHECK(operation->sourcePath == ServiceTests::toFullPath(SourceFilePath));
		CHECK(operation->targetPath == ServiceTests::toFullPath(TargetFilePath));

		Filesystem::runFileCopyTask();
		CHECK(ServiceTests::hasNoErrors());
		REQUIRE(ServiceTests::hasOneMessage());
		CHECK(ServiceTests::get(0).messageType == RequestVerificationService::MessageType::SuccessfulCompletionOfExecution);
		CHECK(readRequestApplicationId(ServiceTests::get(0)) == CopyRequestApplicationId);
		CHECK(fs::exists(SourceFilePath));
		CHECK(fs::exists(TargetFilePath));
		CHECK(Services.fileManagement.findFileCopyOperation(OperationId) == nullptr);
	}

	SECTION("The operation ID is in use") {
		requestFileCopyOperation(FileManagementService::MessageType::CopyFile, OperationId);
		requestFileCopyOperation(FileManagementService::MessageType::CopyFile, OperationId);
		CHECK(ServiceTests::countErrors() == expectedErrors);
		CHECK(ServiceTests::thrownError(ErrorHandler::ExecutionStartErrorType::FileCopyOperationIdAlreadyInUse));
		Filesystem::runFileCopyTask();
		CHECK(fs::exists(TargetFilePath));
	}

	SECTION("The source file does not exist") {
		constexpr const char* missingFileName = "missingFile";
		requestFileCopyOperation(FileManagementService::MessageType::CopyFile, OperationId, SourceRepository, missingFileName);
		CHECK(ServiceTests::countErrors() == expectedErrors);
		CHECK(ServiceTests::thrownError(ErrorHandler::ExecutionStartErrorType::ObjectPathIsInvalid));
		CHECK(Services.fileManagement.findFileCopyOperation(OperationId) == nullptr);
	}

	SECTION("The source is a directory") {
		constexpr const char* parentRepository = "st23";
		constexpr const char* directoryName = "source";
		requestFileCopyOperation(FileManagementService::MessageType::CopyFile, OperationId, parentRepository, directoryName);
		CHECK(ServiceTests::countErrors() == expectedErrors);
		CHECK(ServiceTests::thrownError(ErrorHandler::ExecutionStartErrorType::FileCopyOperationRequestedOnDirectory));
	}

	SECTION("The target file name has a wildcard") {
		constexpr const char* targetFileName = "file*";
		requestFileCopyOperation(FileManagementService::MessageType::CopyFile, OperationId, SourceRepository, CopiedFileName,
		                         TargetRepository, targetFileName);
		CHECK(ServiceTests::countErrors() == expectedErrors);
		CHECK(ServiceTests::thrownError(ErrorHandler::ExecutionStartErrorType::UnexpectedWildcard));
	}

	SECTION("The source file name has a wildcard") {
		constexpr const char* sourceFileName = "file*";
		requestFileCopyOperation(FileManagementService::MessageType::CopyFile, OperationId, SourceRepository, sourceFileName);
		CHECK(ServiceTests::countErrors() == expectedErrors);
		CHECK(ServiceTests::thrownError(ErrorHandler::ExecutionStartErrorType::UnexpectedWildcard));
		CHECK(Services.fileManagement.findFileCopyOperation(OperationId) == nullptr);
	}

	SECTION("A file is copied to a remote repository and back") {
		constexpr uint64_t completedOperations = 2;
		constexpr const char* remoteRepository = "remote/destination";
		const std::string remoteFilePath = std::string(remoteRepository) + "/" + CopiedFileName;
		fs::create_directories(remoteRepository);

		requestFileCopyOperation(FileManagementService::MessageType::CopyFile, OperationId, SourceRepository, CopiedFileName,
		                         remoteRepository);
		Filesystem::runFileCopyTask();
		CHECK(ServiceTests::hasNoErrors());
		CHECK(fs::exists(remoteFilePath));

		requestFileCopyOperation(FileManagementService::MessageType::CopyFile, SecondOperationId, remoteRepository, CopiedFileName,
		                         TargetRepository);
		Filesystem::runFileCopyTask();
		CHECK(ServiceTests::hasNoErrors());
		CHECK(fs::exists(TargetFilePath));
		REQUIRE(ServiceTests::count() == completedOperations);
		CHECK(ServiceTests::get(0).messageType == RequestVerificationService::MessageType::SuccessfulCompletionOfExecution);
		CHECK(ServiceTests::get(1).messageType == RequestVerificationService::MessageType::SuccessfulCompletionOfExecution);
		CHECK(Services.fileManagement.findFileCopyOperation(OperationId) == nullptr);
		CHECK(Services.fileManagement.findFileCopyOperation(SecondOperationId) == nullptr);
	}

	SECTION("Operation ID 0 is accepted") {
		constexpr FileCopyOperationId zeroOperationId = 0;
		requestFileCopyOperation(FileManagementService::MessageType::CopyFile, zeroOperationId);
		CHECK(ServiceTests::hasNoErrors());
		CHECK(Services.fileManagement.findFileCopyOperation(zeroOperationId) != nullptr);
		Filesystem::runFileCopyTask();
		CHECK(ServiceTests::hasNoErrors());
		CHECK(fs::exists(TargetFilePath));
	}

	SECTION("Both files are remote") {
		constexpr const char* remoteSourceRepository = "remote/source";
		constexpr const char* remoteTargetRepository = "remote/destination";
		fs::create_directories(remoteSourceRepository);
		fs::create_directories(remoteTargetRepository);
		std::ofstream(std::string(remoteSourceRepository) + "/" + CopiedFileName) << CopiedFileContents;
		requestFileCopyOperation(FileManagementService::MessageType::CopyFile, OperationId, remoteSourceRepository, CopiedFileName,
		                         remoteTargetRepository);
		CHECK(ServiceTests::countErrors() == expectedErrors);
		CHECK(ServiceTests::thrownError(ErrorHandler::ExecutionStartErrorType::FileCopyOperationRequestedFromRemoteToRemoteRepository));
	}

	SECTION("A locked file can be copied") {
		REQUIRE(Filesystem::lockFile(ServiceTests::toFullPath(SourceFilePath)).has_value());
		requestFileCopyOperation(FileManagementService::MessageType::CopyFile, OperationId);
		Filesystem::runFileCopyTask();
		CHECK(ServiceTests::hasNoErrors());
		CHECK(fs::exists(TargetFilePath));
	}

	SECTION("A file bigger than one chunk is copied") {
		constexpr size_t fileSize = 3000;
		createCopiedFile(std::string(fileSize, 'x'));
		requestFileCopyOperation(FileManagementService::MessageType::CopyFile, OperationId);
		Filesystem::runFileCopyTask();
		CHECK(ServiceTests::hasNoErrors());
		REQUIRE(ServiceTests::hasOneMessage());
		CHECK(ServiceTests::get(0).messageType == RequestVerificationService::MessageType::SuccessfulCompletionOfExecution);
		CHECK(fs::file_size(TargetFilePath) == fileSize);
		CHECK(Services.fileManagement.findFileCopyOperation(OperationId) == nullptr);
	}

	SECTION("A full path longer than an object path is copied") {
		const std::string longFileName(Filesystem::ObjectPathSize - std::string(SourceRepository).size(), 'f');
		const std::string longSourcePath = std::string(SourceRepository) + "/" + longFileName;
		REQUIRE(longSourcePath.size() > Filesystem::ObjectPathSize);
		std::ofstream(longSourcePath) << CopiedFileContents;
		requestFileCopyOperation(FileManagementService::MessageType::CopyFile, OperationId, SourceRepository, longFileName.c_str());
		Filesystem::runFileCopyTask();
		CHECK(ServiceTests::hasNoErrors());
		CHECK(fs::exists(TargetFilePath));
	}

	SECTION("The target file exists") {
		constexpr const char* targetFileContents = "target data";
		std::ofstream(TargetFilePath) << targetFileContents;
		requestFileCopyOperation(FileManagementService::MessageType::CopyFile, OperationId);
		Filesystem::runFileCopyTask();
		CHECK(ServiceTests::countErrors() == expectedErrors);
		CHECK(ServiceTests::thrownError(ErrorHandler::ExecutionCompletionErrorType::DestinationFileAlreadyExists));
		REQUIRE(ServiceTests::hasOneMessage());
		CHECK(ServiceTests::get(0).messageType == RequestVerificationService::MessageType::FailedCompletionOfExecution);
		CHECK(fs::exists(SourceFilePath));
		CHECK(fs::file_size(TargetFilePath) == std::string(targetFileContents).size());
	}

	SECTION("The target repository does not exist") {
		constexpr const char* missingRepository = "st23/missing";
		requestFileCopyOperation(FileManagementService::MessageType::CopyFile, OperationId, SourceRepository, CopiedFileName,
		                         missingRepository);
		CHECK(ServiceTests::hasNoErrors());
		Filesystem::runFileCopyTask();
		CHECK(ServiceTests::countErrors() == expectedErrors);
		CHECK(ServiceTests::thrownError(ErrorHandler::ExecutionCompletionErrorType::FileSystemWriteFailure));
		CHECK(Services.fileManagement.findFileCopyOperation(OperationId) == nullptr);
	}

	SECTION("Every operation slot is taken") {
		constexpr FileCopyOperationId extraOperationId = OperationId + FileManagementService::MaxConcurrentFileCopyOperations;
		for (FileCopyOperationId operationId = OperationId; operationId < extraOperationId; operationId++) {
			registerFileCopyOperation(operationId, FileManagementService::FileCopyOperation::State::PENDING);
		}
		requestFileCopyOperation(FileManagementService::MessageType::CopyFile, extraOperationId);
		CHECK(ServiceTests::countErrors() == expectedErrors);
		CHECK(ServiceTests::thrownError(ErrorHandler::ExecutionStartErrorType::MaximumNumberOfFileCopyOperationsReached));
		CHECK(Services.fileManagement.findFileCopyOperation(extraOperationId) == nullptr);
	}

	fs::remove_all("st23");
	fs::remove_all("remote");
}

TEST_CASE("Move a file TC[23,15]", "[service][st23]") {
	constexpr int expectedErrors = 1;
	ServiceTests::reset();
	createCopiedFile();

	SECTION("The file is moved") {
		requestFileCopyOperation(FileManagementService::MessageType::MoveFile, OperationId);
		Filesystem::runFileCopyTask();
		CHECK(ServiceTests::hasNoErrors());
		REQUIRE(ServiceTests::hasOneMessage());
		CHECK(ServiceTests::get(0).messageType == RequestVerificationService::MessageType::SuccessfulCompletionOfExecution);
		CHECK(fs::exists(TargetFilePath));
		CHECK_FALSE(fs::exists(SourceFilePath));
	}

	SECTION("The operation ID is in use") {
		requestFileCopyOperation(FileManagementService::MessageType::MoveFile, OperationId);
		requestFileCopyOperation(FileManagementService::MessageType::MoveFile, OperationId);
		CHECK(ServiceTests::countErrors() == expectedErrors);
		CHECK(ServiceTests::thrownError(ErrorHandler::ExecutionStartErrorType::FileCopyOperationIdAlreadyInUse));
		Filesystem::runFileCopyTask();
		CHECK(fs::exists(TargetFilePath));
	}

	SECTION("The source file does not exist") {
		constexpr const char* missingFileName = "missingFile";
		requestFileCopyOperation(FileManagementService::MessageType::MoveFile, OperationId, SourceRepository, missingFileName);
		CHECK(ServiceTests::countErrors() == expectedErrors);
		CHECK(ServiceTests::thrownError(ErrorHandler::ExecutionStartErrorType::ObjectPathIsInvalid));
		CHECK(Services.fileManagement.findFileCopyOperation(OperationId) == nullptr);
	}

	SECTION("A locked file can't be moved") {
		REQUIRE(Filesystem::lockFile(ServiceTests::toFullPath(SourceFilePath)).has_value());
		requestFileCopyOperation(FileManagementService::MessageType::MoveFile, OperationId);
		CHECK(ServiceTests::countErrors() == expectedErrors);
		CHECK(ServiceTests::thrownError(ErrorHandler::ExecutionStartErrorType::FileCopyOperationRequestedOnLockedFile));
		CHECK(fs::exists(SourceFilePath));
		CHECK(Services.fileManagement.findFileCopyOperation(OperationId) == nullptr);
	}

	SECTION("A file locked after the request isn't moved") {
		requestFileCopyOperation(FileManagementService::MessageType::MoveFile, OperationId);
		REQUIRE(ServiceTests::hasNoErrors());
		REQUIRE(Filesystem::lockFile(ServiceTests::toFullPath(SourceFilePath)).has_value());
		Filesystem::runFileCopyTask();
		CHECK(ServiceTests::countErrors() == expectedErrors);
		CHECK(ServiceTests::thrownError(ErrorHandler::ExecutionCompletionErrorType::FailedToDeleteMovedFile));
		CHECK(fs::exists(SourceFilePath));
		CHECK_FALSE(fs::exists(TargetFilePath));
	}

	SECTION("The target file exists") {
		std::ofstream(TargetFilePath) << CopiedFileContents;
		requestFileCopyOperation(FileManagementService::MessageType::MoveFile, OperationId);
		Filesystem::runFileCopyTask();
		CHECK(ServiceTests::countErrors() == expectedErrors);
		CHECK(ServiceTests::thrownError(ErrorHandler::ExecutionCompletionErrorType::DestinationFileAlreadyExists));
		CHECK(fs::exists(SourceFilePath));
		CHECK(fs::exists(TargetFilePath));
	}

	fs::remove_all("st23");
}

TEST_CASE("A truncated list of operation IDs leaves active copies unchanged TC[23,16-18]", "[service][st23]") {
	using State = FileManagementService::FileCopyOperation::State;
	using Type = FileManagementService::MessageType;
	const auto type = GENERATE(Type::SuspendFileCopyOperation, Type::ResumeFileCopyOperation, Type::AbortFileCopyOperation);
	ServiceTests::reset();

	const auto initialState = type == Type::ResumeFileCopyOperation ? State::ON_HOLD : State::IN_PROGRESS;
	constexpr FileCopyOperationId ZeroId = 0;
	const auto& first = registerFileCopyOperation(OperationId, initialState);
	const auto& second = registerFileCopyOperation(ZeroId, initialState);
	Message request = createOperationIdRequest(type, {OperationId, ZeroId});

	checkTruncatedRequest(request);
	CHECK(first.state == initialState);
	CHECK(second.state == initialState);
}

TEST_CASE("Suspend file copy operations TC[23,16]", "[service][st23]") {
	using State = FileManagementService::FileCopyOperation::State;
	constexpr int expectedErrors = 1;
	ServiceTests::reset();

	SECTION("Suspend one operation") {
		auto& operation = registerFileCopyOperation(OperationId, State::IN_PROGRESS);
		requestFileCopyOperations(FileManagementService::MessageType::SuspendFileCopyOperation, {OperationId});
		CHECK(ServiceTests::hasNoErrors());
		CHECK(operation.state == State::ON_HOLD);
	}

	SECTION("Suspend several operations") {
		auto& inProgressOperation = registerFileCopyOperation(OperationId, State::IN_PROGRESS);
		auto& pendingOperation = registerFileCopyOperation(SecondOperationId, State::PENDING);
		requestFileCopyOperations(FileManagementService::MessageType::SuspendFileCopyOperation, {OperationId, SecondOperationId});
		CHECK(ServiceTests::hasNoErrors());
		CHECK(inProgressOperation.state == State::ON_HOLD);
		CHECK(pendingOperation.state == State::ON_HOLD);
	}

	SECTION("An unknown operation doesn't stop the others") {
		auto& operation = registerFileCopyOperation(OperationId, State::IN_PROGRESS);
		requestFileCopyOperations(FileManagementService::MessageType::SuspendFileCopyOperation, {UnknownOperationId, OperationId});
		CHECK(ServiceTests::countErrors() == expectedErrors);
		CHECK(ServiceTests::thrownError(ErrorHandler::ExecutionStartErrorType::FileCopyOperationIdNotFound));
		CHECK(operation.state == State::ON_HOLD);
	}

	SECTION("Suspend operation 0 when no operation exists") {
		requestFileCopyOperations(FileManagementService::MessageType::SuspendFileCopyOperation, {FileManagementService::InvalidOperationId});
		CHECK(ServiceTests::countErrors() == expectedErrors);
		CHECK(ServiceTests::thrownError(ErrorHandler::ExecutionStartErrorType::FileCopyOperationIdNotFound));
	}

	SECTION("A suspended operation that has transferred its file completes") {
		constexpr uint32_t totalBytes = 3000;
		auto& operation = registerFileCopyOperation(OperationId, State::IN_PROGRESS);
		requestFileCopyOperations(FileManagementService::MessageType::SuspendFileCopyOperation, {OperationId});
		CHECK(Services.fileManagement.updateOperationProgress(OperationId, totalBytes, totalBytes));
		CHECK(operation.state == State::ON_HOLD);
		Services.fileManagement.notifyOperationSuccess(OperationId);
		CHECK(ServiceTests::hasNoErrors());
		REQUIRE(ServiceTests::hasOneMessage());
		CHECK(ServiceTests::get(0).messageType == RequestVerificationService::MessageType::SuccessfulCompletionOfExecution);
	}

	SECTION("Suspend a copy that hasn't started") {
		createCopiedFile();
		requestFileCopyOperation(FileManagementService::MessageType::CopyFile, OperationId);
		requestFileCopyOperations(FileManagementService::MessageType::SuspendFileCopyOperation, {OperationId});
		auto* operation = Services.fileManagement.findFileCopyOperation(OperationId);
		REQUIRE(operation != nullptr);
		CHECK(operation->state == State::ON_HOLD);
		Filesystem::runFileCopyTask();
		CHECK_FALSE(fs::exists(TargetFilePath));

		requestFileCopyOperations(FileManagementService::MessageType::ResumeFileCopyOperation, {OperationId});
		CHECK(operation->state == State::PENDING);
		Filesystem::runFileCopyTask();
		CHECK(ServiceTests::hasNoErrors());
		CHECK(fs::exists(TargetFilePath));
		CHECK(Services.fileManagement.findFileCopyOperation(OperationId) == nullptr);
		fs::remove_all("st23");
	}
}

TEST_CASE("Resume file copy operations TC[23,17]", "[service][st23]") {
	using State = FileManagementService::FileCopyOperation::State;
	constexpr int expectedErrors = 1;
	ServiceTests::reset();

	SECTION("Resume one operation") {
		auto& operation = registerFileCopyOperation(OperationId, State::ON_HOLD);
		requestFileCopyOperations(FileManagementService::MessageType::ResumeFileCopyOperation, {OperationId});
		CHECK(ServiceTests::hasNoErrors());
		CHECK(operation.state == State::PENDING);
	}

	SECTION("Resume several operations") {
		auto& firstOperation = registerFileCopyOperation(OperationId, State::ON_HOLD);
		auto& secondOperation = registerFileCopyOperation(SecondOperationId, State::ON_HOLD);
		requestFileCopyOperations(FileManagementService::MessageType::ResumeFileCopyOperation, {OperationId, SecondOperationId});
		CHECK(ServiceTests::hasNoErrors());
		CHECK(firstOperation.state == State::PENDING);
		CHECK(secondOperation.state == State::PENDING);
	}

	SECTION("Resume leaves an operation that is not on hold as it is") {
		auto& operation = registerFileCopyOperation(OperationId, State::IN_PROGRESS);
		requestFileCopyOperations(FileManagementService::MessageType::ResumeFileCopyOperation, {OperationId});
		CHECK(ServiceTests::hasNoErrors());
		CHECK(operation.state == State::IN_PROGRESS);
	}

	SECTION("A resumed operation continues and completes") {
		constexpr uint32_t totalBytes = 3000;
		auto& operation = registerFileCopyOperation(OperationId, State::IN_PROGRESS);
		requestFileCopyOperations(FileManagementService::MessageType::SuspendFileCopyOperation, {OperationId});
		requestFileCopyOperations(FileManagementService::MessageType::ResumeFileCopyOperation, {OperationId});
		CHECK(operation.state == State::PENDING);
		CHECK(Services.fileManagement.updateOperationProgress(OperationId, totalBytes, totalBytes));
		CHECK(operation.state == State::IN_PROGRESS);
		Services.fileManagement.notifyOperationSuccess(OperationId);
		CHECK(ServiceTests::hasNoErrors());
		REQUIRE(ServiceTests::hasOneMessage());
		CHECK(ServiceTests::get(0).messageType == RequestVerificationService::MessageType::SuccessfulCompletionOfExecution);
		CHECK(Services.fileManagement.findFileCopyOperation(OperationId) == nullptr);
	}

	SECTION("Resume operation 0 when no operation exists") {
		requestFileCopyOperations(FileManagementService::MessageType::ResumeFileCopyOperation, {FileManagementService::InvalidOperationId});
		CHECK(ServiceTests::countErrors() == expectedErrors);
		CHECK(ServiceTests::thrownError(ErrorHandler::ExecutionStartErrorType::FileCopyOperationIdNotFound));
	}

	SECTION("An unknown operation doesn't stop the others") {
		auto& operation = registerFileCopyOperation(OperationId, State::ON_HOLD);
		requestFileCopyOperations(FileManagementService::MessageType::ResumeFileCopyOperation, {UnknownOperationId, OperationId});
		CHECK(ServiceTests::countErrors() == expectedErrors);
		CHECK(ServiceTests::thrownError(ErrorHandler::ExecutionStartErrorType::FileCopyOperationIdNotFound));
		CHECK(operation.state == State::PENDING);
	}
}

TEST_CASE("Abort file copy operations TC[23,18]", "[service][st23]") {
	using State = FileManagementService::FileCopyOperation::State;
	ServiceTests::reset();

	SECTION("Abort one operation") {
		constexpr int abortedOperations = 1;
		registerFileCopyOperation(OperationId, State::IN_PROGRESS);
		requestFileCopyOperations(FileManagementService::MessageType::AbortFileCopyOperation, {OperationId});
		CHECK(ServiceTests::countErrors() == abortedOperations);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::ExecutionCompletionErrorType::FileCopyOperationAborted) == abortedOperations);
		REQUIRE(ServiceTests::hasOneMessage());
		CHECK(ServiceTests::get(0).messageType == RequestVerificationService::MessageType::FailedCompletionOfExecution);
		CHECK(Services.fileManagement.findFileCopyOperation(OperationId) == nullptr);
	}

	SECTION("Abort several operations") {
		constexpr int abortedOperations = 2;
		registerFileCopyOperation(OperationId, State::IN_PROGRESS);
		registerFileCopyOperation(SecondOperationId, State::ON_HOLD);
		requestFileCopyOperations(FileManagementService::MessageType::AbortFileCopyOperation, {OperationId, SecondOperationId});
		CHECK(ServiceTests::countErrors() == abortedOperations);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::ExecutionCompletionErrorType::FileCopyOperationAborted) == abortedOperations);
		CHECK(Services.fileManagement.findFileCopyOperation(OperationId) == nullptr);
		CHECK(Services.fileManagement.findFileCopyOperation(SecondOperationId) == nullptr);
	}

	SECTION("Abort a copy that hasn't started") {
		constexpr int abortedOperations = 1;
		createCopiedFile();
		requestFileCopyOperation(FileManagementService::MessageType::CopyFile, OperationId);
		requestFileCopyOperations(FileManagementService::MessageType::AbortFileCopyOperation, {OperationId});
		Filesystem::runFileCopyTask();
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::ExecutionCompletionErrorType::FileCopyOperationAborted) == abortedOperations);
		REQUIRE(ServiceTests::hasOneMessage());
		CHECK(ServiceTests::get(0).messageType == RequestVerificationService::MessageType::FailedCompletionOfExecution);
		CHECK(readRequestApplicationId(ServiceTests::get(0)) == CopyRequestApplicationId);
		CHECK_FALSE(fs::exists(TargetFilePath));
		fs::remove_all("st23");
	}

	SECTION("An unknown operation doesn't stop the others") {
		constexpr int unknownOperations = 1;
		constexpr int abortedOperations = 1;
		registerFileCopyOperation(OperationId, State::IN_PROGRESS);
		requestFileCopyOperations(FileManagementService::MessageType::AbortFileCopyOperation, {UnknownOperationId, OperationId});
		CHECK(ServiceTests::countErrors() == unknownOperations + abortedOperations);
		CHECK(ServiceTests::thrownError(ErrorHandler::ExecutionStartErrorType::FileCopyOperationIdNotFound));
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::ExecutionCompletionErrorType::FileCopyOperationAborted) == abortedOperations);
		CHECK(Services.fileManagement.findFileCopyOperation(OperationId) == nullptr);
	}

	SECTION("An aborted operation takes no more progress") {
		constexpr int abortedOperations = 1;
		constexpr uint32_t totalBytes = 3000;
		registerFileCopyOperation(OperationId, State::IN_PROGRESS);
		requestFileCopyOperations(FileManagementService::MessageType::AbortFileCopyOperation, {OperationId});
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::ExecutionCompletionErrorType::FileCopyOperationAborted) == abortedOperations);
		CHECK_FALSE(Services.fileManagement.updateOperationProgress(OperationId, totalBytes, totalBytes));
	}
}

TEST_CASE("An invalid repository field in TC[23,19-21] leaves active copies unchanged", "[service][st23]") {
	using State = FileManagementService::FileCopyOperation::State;
	using Type = FileManagementService::MessageType;
	const auto type = GENERATE(Type::SuspendFileCopyOperationInPath, Type::ResumeFileCopyOperationInPath,
	                           Type::AbortFileCopyOperationInPath);
	ServiceTests::reset();
	const auto initialState = (type == Type::ResumeFileCopyOperationInPath ? State::ON_HOLD : State::IN_PROGRESS);
	const auto& first = registerFileCopyOperation(OperationId, initialState);
	const auto& second = registerFileCopyOperation(SecondOperationId, initialState, "other/source", "other/target");
	Message request(FileManagementService::ServiceType, type, Message::TC, 0);

	SECTION("The repository field is missing or incomplete") {
		request.appendOctetString(Filesystem::ObjectPath("st23"));
		checkTruncatedRequest(request);
	}

	SECTION("Reject a null byte in the repository path") {
		request.appendUint16(1);
		request.appendUint8(0);
		MessageParser::execute(request);
		CHECK(ServiceTests::thrownError(ErrorHandler::ObjectPathIsInvalid));
		CHECK(ServiceTests::countErrors() == 1);
	}

	SECTION("The repository path is too long") {
		constexpr size_t Length = Filesystem::ObjectPathSize + 1;
		const std::string path(Length, 's');
		request.appendOctetString(String<Length>(path.c_str()));
		MessageParser::execute(request);
		CHECK(ServiceTests::thrownError(ErrorHandler::PathTooLong));
		CHECK(ServiceTests::countErrors() == 1);
	}

	CHECK(first.state == initialState);
	CHECK(second.state == initialState);
}

TEST_CASE("Suspend/Resume/Abort operations in path TC[23,19-21]", "[service][st23]") {
	using State = FileManagementService::FileCopyOperation::State;
	constexpr const char* otherSourcePath = "other/source/file";
	constexpr const char* otherTargetPath = "other/destination/file";
	constexpr const char* secondSourcePath = "st23/source/file2";
	constexpr const char* secondTargetPath = "st23/destination/file2";
	constexpr const char* rootRepository = "/";
	ServiceTests::reset();

	SECTION("Suspend operations in path") {
		auto& operation = registerFileCopyOperation(OperationId, State::IN_PROGRESS);
		auto& secondOperation = registerFileCopyOperation(SecondOperationId, State::IN_PROGRESS, secondSourcePath, secondTargetPath);
		auto& otherOperation = registerFileCopyOperation(ThirdOperationId, State::IN_PROGRESS, otherSourcePath, otherTargetPath);
		requestFileCopyOperationsInPath(FileManagementService::MessageType::SuspendFileCopyOperationInPath, SourceRepository);
		CHECK(ServiceTests::hasNoErrors());
		CHECK(operation.state == State::ON_HOLD);
		CHECK(secondOperation.state == State::ON_HOLD);
		CHECK(otherOperation.state == State::IN_PROGRESS);
	}

	SECTION("Resume operations in path") {
		auto& operation = registerFileCopyOperation(OperationId, State::ON_HOLD);
		auto& otherOperation = registerFileCopyOperation(SecondOperationId, State::ON_HOLD, otherSourcePath, otherTargetPath);
		requestFileCopyOperationsInPath(FileManagementService::MessageType::ResumeFileCopyOperationInPath, SourceRepository);
		CHECK(ServiceTests::hasNoErrors());
		CHECK(operation.state == State::PENDING);
		CHECK(otherOperation.state == State::ON_HOLD);
	}

	SECTION("Resume in path leaves an operation that is not on hold as it is") {
		auto& operation = registerFileCopyOperation(OperationId, State::IN_PROGRESS);
		auto& onHoldOperation = registerFileCopyOperation(SecondOperationId, State::ON_HOLD);
		requestFileCopyOperationsInPath(FileManagementService::MessageType::ResumeFileCopyOperationInPath, SourceRepository);
		CHECK(ServiceTests::hasNoErrors());
		CHECK(operation.state == State::IN_PROGRESS);
		CHECK(onHoldOperation.state == State::PENDING);
	}

	SECTION("Abort operations in path") {
		constexpr int abortedOperations = 2;
		registerFileCopyOperation(OperationId, State::IN_PROGRESS);
		registerFileCopyOperation(SecondOperationId, State::ON_HOLD, secondSourcePath, secondTargetPath);
		auto& otherOperation = registerFileCopyOperation(ThirdOperationId, State::IN_PROGRESS, otherSourcePath, otherTargetPath);
		requestFileCopyOperationsInPath(FileManagementService::MessageType::AbortFileCopyOperationInPath, SourceRepository);
		CHECK(ServiceTests::countErrors() == abortedOperations);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::ExecutionCompletionErrorType::FileCopyOperationAborted) == abortedOperations);
		CHECK(Services.fileManagement.findFileCopyOperation(OperationId) == nullptr);
		CHECK(Services.fileManagement.findFileCopyOperation(SecondOperationId) == nullptr);
		CHECK(otherOperation.state == State::IN_PROGRESS);
	}

	SECTION("Suspend in path matches the target path too") {
		auto& operation = registerFileCopyOperation(OperationId, State::IN_PROGRESS, otherSourcePath, TargetFilePath);
		requestFileCopyOperationsInPath(FileManagementService::MessageType::SuspendFileCopyOperationInPath, TargetRepository);
		CHECK(ServiceTests::hasNoErrors());
		CHECK(operation.state == State::ON_HOLD);
	}

	SECTION("Repeated slashes in a directly registered copy do not prevent a repository match") {
		using Type = FileManagementService::MessageType;
		auto& operation = registerFileCopyOperation(OperationId, State::IN_PROGRESS,
		                                           "st23//source/file", "st23///destination/file");
		REQUIRE(operation.state == State::IN_PROGRESS);
		requestFileCopyOperationsInPath(Type::SuspendFileCopyOperationInPath, "st23//source");
		REQUIRE(operation.state == State::ON_HOLD);
		requestFileCopyOperationsInPath(Type::ResumeFileCopyOperationInPath, TargetRepository);
		CHECK(operation.state == State::PENDING);
		CHECK(ServiceTests::hasNoErrors());
	}

	SECTION("Resume and abort operations in the root path") {
		const char* root = GENERATE("", "/", "///");
		constexpr uint8_t ongoingOperations = 2;
		constexpr int abortedOperations = 2;
		auto& operation = registerFileCopyOperation(OperationId, State::ON_HOLD);
		auto& otherOperation = registerFileCopyOperation(SecondOperationId, State::ON_HOLD, otherSourcePath, otherTargetPath);

		requestFileCopyOperationsInPath(FileManagementService::MessageType::ResumeFileCopyOperationInPath, root);
		CHECK(operation.state == State::PENDING);
		CHECK(otherOperation.state == State::PENDING);
		Services.fileManagement.generateFileCopyStatusReport();
		REQUIRE(ServiceTests::hasOneMessage());
		CHECK(ServiceTests::get(0).readUint8() == ongoingOperations);

		requestFileCopyOperationsInPath(FileManagementService::MessageType::AbortFileCopyOperationInPath, root);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::ExecutionCompletionErrorType::FileCopyOperationAborted) == abortedOperations);
		CHECK(Services.fileManagement.findFileCopyOperation(OperationId) == nullptr);
		CHECK(Services.fileManagement.findFileCopyOperation(SecondOperationId) == nullptr);
	}

	SECTION("Abort operations in path when no operation is on-going") {
		constexpr int expectedErrors = 1;
		requestFileCopyOperationsInPath(FileManagementService::MessageType::AbortFileCopyOperationInPath, SourceRepository);
		CHECK(ServiceTests::countErrors() == expectedErrors);
		CHECK(ServiceTests::thrownError(ErrorHandler::ExecutionStartErrorType::NoActiveFileCopyOperationsFound));
	}

	SECTION("Abort operations in a path that no operation involves") {
		constexpr const char* otherRepository = "other";
		auto& operation = registerFileCopyOperation(OperationId, State::PENDING);
		requestFileCopyOperationsInPath(FileManagementService::MessageType::AbortFileCopyOperationInPath, otherRepository);
		CHECK(ServiceTests::hasNoErrors());
		CHECK(Services.fileManagement.findFileCopyOperation(OperationId) == &operation);
		CHECK(operation.state == State::PENDING);
	}

	SECTION("Repository paths match whole directory names") {
		const char* repositoryWithSlashes = GENERATE("/st23/source/", "//st23///source//");
		constexpr const char* siblingSourcePath = "st23/sourceExtra/file";
		constexpr const char* siblingTargetPath = "st23/destinationExtra/file";
		auto& operation = registerFileCopyOperation(OperationId, State::PENDING);
		auto& siblingOperation = registerFileCopyOperation(SecondOperationId, State::PENDING, siblingSourcePath, siblingTargetPath);
		auto& otherOperation = registerFileCopyOperation(ThirdOperationId, State::PENDING, otherSourcePath, otherTargetPath);

		requestFileCopyOperationsInPath(FileManagementService::MessageType::SuspendFileCopyOperationInPath, repositoryWithSlashes);
		CHECK(operation.state == State::ON_HOLD);
		CHECK(siblingOperation.state == State::PENDING);
		CHECK(otherOperation.state == State::PENDING);

		requestFileCopyOperationsInPath(FileManagementService::MessageType::SuspendFileCopyOperationInPath, rootRepository);
		CHECK(siblingOperation.state == State::ON_HOLD);
		CHECK(otherOperation.state == State::ON_HOLD);
		CHECK(ServiceTests::hasNoErrors());
	}
}

TEST_CASE("Periodic file copy status reporting TC[23,22-24]", "[service][st23]") {
	constexpr int expectedErrors = 1;
	auto enablePeriodicReporting = [](uint16_t intervalMs) {
		Message request(FileManagementService::ServiceType, FileManagementService::MessageType::EnablePeriodicReportingOfFileCopy, Message::TC, 0);
		request.appendUint16(intervalMs);
		MessageParser::execute(request);
	};
	ServiceTests::reset();

	SECTION("Enable periodic reporting") {
		constexpr uint16_t reportingIntervalMs = FileManagementService::MaxFileCopyReportingIntervalMs;
		REQUIRE_FALSE(Services.fileManagement.getPeriodicFileCopyReportingStatus());
		enablePeriodicReporting(reportingIntervalMs);
		CHECK(ServiceTests::hasNoErrors());
		CHECK(Services.fileManagement.getPeriodicFileCopyReportingStatus());
		CHECK(Services.fileManagement.getFileCopyReportingIntervalMs() == reportingIntervalMs);
	}

	SECTION("Interval too small") {
		constexpr uint16_t tooShortIntervalMs = FileManagementService::MinFileCopyReportingIntervalMs - 1;
		enablePeriodicReporting(tooShortIntervalMs);
		CHECK(ServiceTests::countErrors() == expectedErrors);
		CHECK(ServiceTests::thrownError(ErrorHandler::ExecutionStartErrorType::InvalidReportingInterval));
		CHECK_FALSE(Services.fileManagement.getPeriodicFileCopyReportingStatus());
		CHECK(Services.fileManagement.getFileCopyReportingIntervalMs() == FileManagementService::DefaultFileCopyReportingIntervalMs);
	}

	SECTION("Interval too large") {
		constexpr uint16_t reportingIntervalMs = FileManagementService::MaxFileCopyReportingIntervalMs;
		constexpr uint16_t tooLongIntervalMs = FileManagementService::MaxFileCopyReportingIntervalMs + 1;
		enablePeriodicReporting(reportingIntervalMs);
		REQUIRE(Services.fileManagement.getPeriodicFileCopyReportingStatus());
		enablePeriodicReporting(tooLongIntervalMs);
		CHECK(ServiceTests::countErrors() == expectedErrors);
		CHECK(ServiceTests::thrownError(ErrorHandler::ExecutionStartErrorType::InvalidReportingInterval));
		CHECK(Services.fileManagement.getPeriodicFileCopyReportingStatus());
		CHECK(Services.fileManagement.getFileCopyReportingIntervalMs() == reportingIntervalMs);
	}

	SECTION("Enabling the reporting again sets the new interval") {
		enablePeriodicReporting(FileManagementService::MinFileCopyReportingIntervalMs);
		enablePeriodicReporting(FileManagementService::MaxFileCopyReportingIntervalMs);
		CHECK(ServiceTests::hasNoErrors());
		CHECK(Services.fileManagement.getPeriodicFileCopyReportingStatus());
		CHECK(Services.fileManagement.getFileCopyReportingIntervalMs() == FileManagementService::MaxFileCopyReportingIntervalMs);
	}

	SECTION("Disable periodic reporting") {
		enablePeriodicReporting(FileManagementService::MinFileCopyReportingIntervalMs);
		REQUIRE(Services.fileManagement.getPeriodicFileCopyReportingStatus());
		Message request(FileManagementService::ServiceType, FileManagementService::MessageType::DisablePeriodicReportingOfFileCopy, Message::TC, 0);
		MessageParser::execute(request);
		CHECK(ServiceTests::hasNoErrors());
		CHECK_FALSE(Services.fileManagement.getPeriodicFileCopyReportingStatus());
	}
}

TEST_CASE("File copy status report TM[23,23]", "[service][st23]") {
	using State = FileManagementService::FileCopyOperation::State;
	constexpr uint8_t pendingStatus = 0;
	constexpr uint8_t inProgressStatus = 1;
	constexpr uint8_t onHoldStatus = 2;
	constexpr uint8_t noProgress = 0;
	ServiceTests::reset();

	SECTION("Every on-going operation is reported") {
		const std::map<FileCopyOperationId, uint8_t> expectedStatuses = {
		    {OperationId, pendingStatus},
		    {SecondOperationId, inProgressStatus},
		    {ThirdOperationId, onHoldStatus}};
		registerFileCopyOperation(OperationId, State::PENDING);
		registerFileCopyOperation(SecondOperationId, State::IN_PROGRESS);
		registerFileCopyOperation(ThirdOperationId, State::ON_HOLD);
		Services.fileManagement.generateFileCopyStatusReport();
		REQUIRE(ServiceTests::hasOneMessage());
		Message report = ServiceTests::get(0);
		CHECK(report.messageType == FileManagementService::MessageType::FileCopyStatusReport);
		REQUIRE(report.readUint8() == expectedStatuses.size());
		std::map<FileCopyOperationId, uint8_t> statuses;
		for (size_t operation = 0; operation < expectedStatuses.size(); operation++) {
			const auto operationId = report.read<FileCopyOperationId>();
			statuses[operationId] = report.readUint8();
			CHECK(report.readUint8() == noProgress);
		}
		CHECK(statuses == expectedStatuses);
		CHECK(report.readPosition == report.dataSize);
	}

	SECTION("The progress of an operation is a percentage of the file") {
		constexpr uint8_t reportedOperations = 1;
		constexpr uint32_t totalBytes = 4000;
		constexpr uint32_t bytesTransferred = 1000;
		constexpr uint8_t progressPercentage = 25;
		registerFileCopyOperation(OperationId, State::IN_PROGRESS);
		REQUIRE(Services.fileManagement.updateOperationProgress(OperationId, bytesTransferred, totalBytes));
		Services.fileManagement.generateFileCopyStatusReport();
		REQUIRE(ServiceTests::hasOneMessage());
		Message report = ServiceTests::get(0);
		REQUIRE(report.readUint8() == reportedOperations);
		CHECK(report.read<FileCopyOperationId>() == OperationId);
		CHECK(report.readUint8() == inProgressStatus);
		CHECK(report.readUint8() == progressPercentage);
		CHECK(report.readPosition == report.dataSize);
	}

	SECTION("The progress of a 100 MB file doesn't overflow") {
		constexpr uint8_t reportedOperations = 1;
		constexpr uint32_t totalBytes = 100000000;
		constexpr uint32_t bytesTransferred = 75000000;
		constexpr uint8_t progressPercentage = 75;
		registerFileCopyOperation(OperationId, State::IN_PROGRESS);
		REQUIRE(Services.fileManagement.updateOperationProgress(OperationId, bytesTransferred, totalBytes));
		Services.fileManagement.generateFileCopyStatusReport();
		REQUIRE(ServiceTests::hasOneMessage());
		Message report = ServiceTests::get(0);
		REQUIRE(report.readUint8() == reportedOperations);
		CHECK(report.read<FileCopyOperationId>() == OperationId);
		CHECK(report.readUint8() == inProgressStatus);
		CHECK(report.readUint8() == progressPercentage);
	}

	SECTION("Progress past the file size reads as complete") {
		constexpr uint8_t reportedOperations = 1;
		constexpr uint32_t totalBytes = 1000;
		constexpr uint32_t bytesTransferred = 3000;
		constexpr uint8_t completeProgress = 100;
		registerFileCopyOperation(OperationId, State::IN_PROGRESS);
		REQUIRE(Services.fileManagement.updateOperationProgress(OperationId, bytesTransferred, totalBytes));
		Services.fileManagement.generateFileCopyStatusReport();
		REQUIRE(ServiceTests::hasOneMessage());
		Message report = ServiceTests::get(0);
		REQUIRE(report.readUint8() == reportedOperations);
		CHECK(report.read<FileCopyOperationId>() == OperationId);
		CHECK(report.readUint8() == inProgressStatus);
		CHECK(report.readUint8() == completeProgress);
	}

	SECTION("A report with no on-going operation is empty") {
		constexpr uint8_t noOperations = 0;
		Services.fileManagement.generateFileCopyStatusReport();
		REQUIRE(ServiceTests::hasOneMessage());
		Message report = ServiceTests::get(0);
		CHECK(report.readUint8() == noOperations);
		CHECK(report.readPosition == report.dataSize);
	}
}

TEST_CASE("Reports from the file transfer handler", "[service][st23]") {
	using State = FileManagementService::FileCopyOperation::State;
	constexpr int expectedErrors = 1;
	ServiceTests::reset();

	SECTION("Each file system failure gives its completion error") {
		using Filesystem::Error;
		using CompletionError = ErrorHandler::ExecutionCompletionErrorType;
		const auto [copyError, completionError] = GENERATE(table<Error, CompletionError>({
		    {Error::FileDoesNotExist, CompletionError::ObjectDoesNotExist},
		    {Error::FileAlreadyExists, CompletionError::DestinationFileAlreadyExists},
		    {Error::ReadFailure, CompletionError::FileSystemReadFailure},
		    {Error::WriteFailure, CompletionError::FileSystemWriteFailure},
		    {Error::CommunicationFailure, CompletionError::FileSystemCommunicationFailure},
		    {Error::InsufficientSpace, CompletionError::FileSystemInsufficientSpace},
		    {Error::FailedToDeleteMovedFile, CompletionError::FailedToDeleteMovedFile},
		    {Error::UnknownError, CompletionError::UnknownExecutionCompletionError}}));
		registerFileCopyOperation(OperationId, State::IN_PROGRESS);
		Services.fileManagement.notifyOperationFailure(OperationId, copyError);
		CHECK(ServiceTests::countErrors() == expectedErrors);
		CHECK(ServiceTests::thrownError(completionError));
		CHECK(Services.fileManagement.findFileCopyOperation(OperationId) == nullptr);
	}

	SECTION("The end of an aborted operation isn't reported again") {
		registerFileCopyOperation(OperationId, State::IN_PROGRESS);
		requestFileCopyOperations(FileManagementService::MessageType::AbortFileCopyOperation, {OperationId});
		Services.fileManagement.notifyOperationSuccess(OperationId);
		Services.fileManagement.notifyOperationFailure(OperationId, Filesystem::Error::WriteFailure);
		CHECK(ServiceTests::countErrors() == expectedErrors);
		CHECK(ServiceTests::thrownError(ErrorHandler::ExecutionCompletionErrorType::FileCopyOperationAborted));
		CHECK(ServiceTests::hasOneMessage());
	}

	SECTION("An operation on hold can't go straight to in progress") {
		auto& operation = registerFileCopyOperation(OperationId, State::ON_HOLD);
		CHECK_FALSE(Services.fileManagement.setOperationState(OperationId, State::IN_PROGRESS));
		CHECK(operation.state == State::ON_HOLD);
	}
}

TEST_CASE("Observe the file copy subservice 6.23.5.6", "[service][st23]") {
	using State = FileManagementService::FileCopyOperation::State;
	ServiceTests::reset();
	CHECK_FALSE(Services.fileManagement.isFileCopyOperationInProgress());
	CHECK_FALSE(Services.fileManagement.isFileCopyOperationOnHold());
	CHECK_FALSE(Services.fileManagement.getPeriodicFileCopyReportingStatus());

	registerFileCopyOperation(OperationId, State::PENDING);
	registerFileCopyOperation(SecondOperationId, State::PENDING);
	CHECK_FALSE(Services.fileManagement.isFileCopyOperationInProgress());
	CHECK_FALSE(Services.fileManagement.isFileCopyOperationOnHold());

	Services.fileManagement.setOperationState(OperationId, State::IN_PROGRESS);
	CHECK(Services.fileManagement.isFileCopyOperationInProgress());
	CHECK_FALSE(Services.fileManagement.isFileCopyOperationOnHold());

	Services.fileManagement.setOperationState(SecondOperationId, State::ON_HOLD);
	CHECK(Services.fileManagement.isFileCopyOperationInProgress());
	CHECK(Services.fileManagement.isFileCopyOperationOnHold());
}

TEST_CASE("Observe available unallocated memory 6.23.4.7", "[service][st23]") {
	uint32_t freeMemory = Services.fileManagement.getUnallocatedMemory();
	CHECK(freeMemory == 42);
}
