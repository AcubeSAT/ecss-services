#include <Message.hpp>
#include <ServicePool.hpp>
#include <Services/FileManagementService.hpp>
#include <catch2/catch_all.hpp>
#include <etl/String.hpp>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include "ServiceTests.hpp"

namespace fs = std::filesystem;

// @todo (#277): Add more tests covering cases where the repository and/or the object path is too long.
// For more information check https://gitlab.com/acubesat/obc/ecss-services/-/merge_requests/80#note_1610840164

TEST_CASE("Create a file TC[23,1]", "[service][st23]") {
	fs::create_directories("st23");

	SECTION("Good scenario") {
		Message message(FileManagementService::ServiceType, FileManagementService::MessageType::CreateFile, Message::TC, 0);
		String<ECSSTCRequestStringSize> repo1 = "st23";
		String<ECSSTCRequestStringSize> file1 = "create_file_1";
		message.appendOctetString(repo1);
		message.appendOctetString(file1);

		bool isFileLocked = false;
		message.appendBoolean(isFileLocked);

		MessageParser::execute(message);
		CHECK(ServiceTests::countErrors() == 0);
		CHECK(fs::exists("st23/create_file_1"));
	}

	SECTION("Max file size is too big") {
		Message message4(FileManagementService::ServiceType, FileManagementService::MessageType::CreateFile, Message::TC,
		                 0);
		String<ECSSTCRequestStringSize> repo4 = "st23";
		String<ECSSTCRequestStringSize> file4 = "file2";
		message4.appendOctetString(repo4);
		message4.appendOctetString(file4);

		message4.appendUint32(FileManagementService::MaxPossibleFileSizeBytes + 10);
		bool isFileLocked = false;
		message4.appendBoolean(isFileLocked);

		MessageParser::execute(message4);
		CHECK(ServiceTests::countErrors() == 1);
		CHECK(ServiceTests::thrownError(ErrorHandler::SizeOfFileIsOutOfBounds));
	}

	SECTION("Repository name has a wildcard") {
		Message message5(FileManagementService::ServiceType, FileManagementService::MessageType::CreateFile, Message::TC,
		                 0);
		String<ECSSTCRequestStringSize> repo5 = "test1*";
		String<ECSSTCRequestStringSize> file5 = "test2";
		message5.appendOctetString(repo5);
		message5.appendOctetString(file5);

		uint32_t maxFileSizeBytes = 100;
		message5.appendUint32(maxFileSizeBytes);
		bool isFileLocked = false;
		message5.appendBoolean(isFileLocked);

		MessageParser::execute(message5);
		CHECK(ServiceTests::countErrors() == 1);
		CHECK(ServiceTests::thrownError(ErrorHandler::UnexpectedWildcard));
	}

	SECTION("The repository path leads to a file instead of a directory") {
		std::ofstream file("st23/create_file_2");
		file.close();
		Message message6(FileManagementService::ServiceType, FileManagementService::MessageType::CreateFile, Message::TC,
		                 0);
		String<ECSSTCRequestStringSize> repo6 = "st23/create_file_2";
		String<ECSSTCRequestStringSize> file6 = "test3";
		message6.appendOctetString(repo6);
		message6.appendOctetString(file6);

		uint32_t maxFileSizeBytes = 100;
		message6.appendUint32(maxFileSizeBytes);
		bool isFileLocked = false;
		message6.appendBoolean(isFileLocked);

		MessageParser::execute(message6);
		CHECK(ServiceTests::countErrors() == 1);
		CHECK(ServiceTests::thrownError(ErrorHandler::RepositoryPathLeadsToFile));
	}

	SECTION("File name has a wildcard") {
		Message message10(FileManagementService::ServiceType, FileManagementService::MessageType::CreateFile, Message::TC,
		                  0);
		String<1024> repo10 = "test1";
		String<1024> file10 = "test2*";
		message10.appendOctetString(repo10);
		message10.appendOctetString(file10);
		uint32_t maxFileSizeBytes = 100;
		message10.appendUint32(maxFileSizeBytes);

		MessageParser::execute(message10);
		CHECK(ServiceTests::countErrors() == 1);
		CHECK(ServiceTests::thrownError(ErrorHandler::UnexpectedWildcard));
	}

	SECTION("File already exists") {
		fs::create_directories("st23/create_file_1");
		Message message11(FileManagementService::ServiceType, FileManagementService::MessageType::CreateFile, Message::TC,
		                  0);
		String<1024> repo11 = "st23";
		String<1024> file11 = "create_file_1";
		message11.appendOctetString(repo11);
		message11.appendOctetString(file11);
		uint32_t maxFileSizeBytes = 100;
		message11.appendUint32(maxFileSizeBytes);

		MessageParser::execute(message11);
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

	Message message(FileManagementService::ServiceType, FileManagementService::MessageType::ReportAttributes,
	                Message::TC, 0);
	String<ECSSTCRequestStringSize> repo1 = "st23";
	String<ECSSTCRequestStringSize> file1 = "report";
	message.appendOctetString(repo1);
	message.appendOctetString(file1);

	MessageParser::execute(message);
	CHECK(ServiceTests::countErrors() == 0);
	REQUIRE(ServiceTests::hasOneMessage());

	// Checking the contents of the report
	Message report = ServiceTests::get(0);
	CHECK(report.serviceType == FileManagementService::ServiceType);

	CHECK(report.readUint16() == 4);
	CHECK(report.readByte() == 's');
	CHECK(report.readByte() == 't');
	CHECK(report.readByte() == '2');
	CHECK(report.readByte() == '3');
	CHECK(report.readUint16() == 6);
	CHECK(report.readByte() == 'r');
	CHECK(report.readByte() == 'e');
	CHECK(report.readByte() == 'p');
	CHECK(report.readByte() == 'o');
	CHECK(report.readByte() == 'r');
	CHECK(report.readByte() == 't');
	CHECK(report.readSint32() == static_cast<int32_t>(fileContents.size()));
	CHECK(report.readBoolean() == false);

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

/**
 * Executes a TC[23,7] find files request
 */
static void requestFindFiles(const char* repositoryPath, const char* searchPattern) {
	Message request(FileManagementService::ServiceType, FileManagementService::MessageType::FindFiles, Message::TC, 0);
	request.appendOctetString(Filesystem::ObjectPath(repositoryPath));
	request.appendOctetString(Filesystem::ObjectPath(searchPattern));
	MessageParser::execute(request);
}

/**
 * Skips the repository path and the search pattern of a TM[23,8] report and reads the number of found files
 */
static uint8_t readFileCount(Message& report) {
	report.readOctetString<Filesystem::ObjectPathSize>();
	report.readOctetString<Filesystem::ObjectPathSize>();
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
		CHECK(report.readOctetString<Filesystem::FullPathSize>() == foundFile);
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
		CHECK(report.readOctetString<Filesystem::ObjectPathSize>() == repo);
		CHECK(report.readOctetString<Filesystem::ObjectPathSize>() == searchPattern);
		CHECK(report.readUint8() == expectedFiles);
		CHECK(report.readPosition == report.dataSize);
	}

	SECTION("Repository path has leading and trailing slashes") {
		const String<ECSSTCRequestStringSize> repo = "st23";

		requestFindFiles("/st23/", "*");
		CHECK(ServiceTests::hasNoErrors());
		REQUIRE(ServiceTests::hasOneMessage());
		CHECK(ServiceTests::get(0).readOctetString<Filesystem::ObjectPathSize>() == repo);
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

	SECTION("Search pattern is invalid") {
		requestFindFiles("st23", "directory/file*");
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
		CHECK(report.readOctetString<Filesystem::ObjectPathSize>() == repo);
		CHECK(report.readOctetString<Filesystem::ObjectPathSize>() == searchPattern);
		CHECK(report.readUint8() == expectedFiles);
		CHECK(report.readOctetString<Filesystem::FullPathSize>() == foundFile);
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
		CHECK(report.readOctetString<Filesystem::FullPathSize>() == Filesystem::Path(foundFile.c_str()));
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
	CHECK(report.readOctetString<Filesystem::ObjectPathSize>() == repo);
	CHECK(report.readOctetString<Filesystem::ObjectPathSize>() == searchPattern);
	CHECK(report.readUint8() == expectedFiles);
	CHECK(report.readOctetString<Filesystem::FullPathSize>() == foundFile);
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
		const size_t namesSize = largestReportSize - headerSize - fileCount * (sizeof(uint16_t) + directory.size());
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

/**
 * Executes a TC[23,11] rename a directory request
 */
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
		REQUIRE(Filesystem::lockFile("st23/directory_to_rename/file").has_value());
		requestRenameDirectory("st23", "directory_to_rename", "newDirectory");
		CHECK(ServiceTests::countErrors() == expectedErrors);
		CHECK(ServiceTests::thrownError(ErrorHandler::AttemptedRenameOnDirectoryThatContainsLockedFile));
		CHECK(fs::is_directory("st23/directory_to_rename"));
		CHECK_FALSE(fs::exists("st23/newDirectory"));
	}

	SECTION("A sub-directory contains a locked file") {
		fs::create_directory("st23/directory_to_rename/inner");
		std::ofstream("st23/directory_to_rename/inner/file").close();
		REQUIRE(Filesystem::lockFile("st23/directory_to_rename/inner/file").has_value());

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

/**
 * Executes a TC[23,12] summary-report the content of a repository request
 */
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

		requestRepositorySummary(repo.c_str());
		CHECK(ServiceTests::hasNoErrors());
		REQUIRE(ServiceTests::hasOneMessage());
		Message report = ServiceTests::get(0);
		CHECK(report.messageType == FileManagementService::MessageType::SummaryDirectoryReport);
		CHECK(report.readOctetString<Filesystem::ObjectPathSize>() == repo);
		CHECK(report.readUint8() == expectedObjects);
		CHECK(report.readPosition == report.dataSize);
	}

	SECTION("Repository path has leading and trailing slashes") {
		requestRepositorySummary("/st23/directory/");
		CHECK(ServiceTests::hasNoErrors());
		REQUIRE(ServiceTests::hasOneMessage());
		CHECK(ServiceTests::get(0).readOctetString<Filesystem::ObjectPathSize>() == repo);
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
		CHECK(report.readOctetString<Filesystem::ObjectPathSize>() == repo);
		CHECK(report.readUint8() == expectedObjects);
		CHECK(report.readUint8() == FileObjectType);
		CHECK(report.readOctetString<Filesystem::ObjectPathSize>() == objectName.c_str());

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
	CHECK(report.readOctetString<Filesystem::ObjectPathSize>() == repo);
	REQUIRE(report.readUint8() == expectedObjects.size());
	std::map<std::string, uint8_t> reportedObjects;
	for (size_t object = 0; object < expectedObjects.size(); object++) {
		const uint8_t objectType = report.readUint8();
		reportedObjects[report.readOctetString<Filesystem::ObjectPathSize>().c_str()] = objectType;
	}
	CHECK(reportedObjects == expectedObjects);
	CHECK(report.readPosition == report.dataSize);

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
		report.readOctetString<Filesystem::ObjectPathSize>();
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

TEST_CASE("Observe available unallocated memory 6.23.4.7", "[service][st23]") {
	uint32_t freeMemory = Services.fileManagement.getUnallocatedMemory();
	CHECK(freeMemory == 42);
}
