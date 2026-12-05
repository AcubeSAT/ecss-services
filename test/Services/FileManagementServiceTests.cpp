#include <Message.hpp>
#include <ServicePool.hpp>
#include <Services/FileManagementService.hpp>
#include <catch2/catch_all.hpp>
#include <etl/String.hpp>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include "Platform/x86/Helpers/TestFilesystem.hpp"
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
		std::ofstream fileToLock("st23/file_to_unlock");
		fileToLock.close();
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
 * The repositories, file and contents that the file copy subservice tests copy
 */
static constexpr const char* SourceRepository = "st23/source";
static constexpr const char* TargetRepository = "st23/destination";
static constexpr const char* CopiedFileName = "file";
static constexpr const char* SourceFilePath = "st23/source/file";
static constexpr const char* TargetFilePath = "st23/destination/file";
static constexpr const char* CopiedFileContents = "data";

/**
 * The identifiers of the file copy operations in the tests. Each section starts with no operation.
 */
static constexpr FileCopyOperationId OperationId = 1;
static constexpr FileCopyOperationId SecondOperationId = 2;
static constexpr FileCopyOperationId ThirdOperationId = 3;
static constexpr FileCopyOperationId UnknownOperationId = 4;

/**
 * Creates the source and target repositories of the file copy tests, and the source file with @p contents
 */
static void createCopiedFile(const std::string& contents = CopiedFileContents) {
	fs::remove_all("st23");
	fs::remove_all("remote");
	fs::create_directories(SourceRepository);
	fs::create_directories(TargetRepository);
	std::ofstream(SourceFilePath) << contents;
}

/**
 * Executes a TC[23,14] copy a file or TC[23,15] move a file request
 */
static void requestFileCopyOperation(FileManagementService::MessageType messageType, FileCopyOperationId operationId,
                                     const char* sourceRepository = SourceRepository, const char* sourceFileName = CopiedFileName,
                                     const char* targetRepository = TargetRepository, const char* targetFileName = CopiedFileName) {
	Message request(FileManagementService::ServiceType, messageType, Message::TC, 0);
	request.append<FileCopyOperationId>(operationId);
	request.appendOctetString(Filesystem::ObjectPath(sourceRepository));
	request.appendOctetString(Filesystem::ObjectPath(sourceFileName));
	request.appendOctetString(Filesystem::ObjectPath(targetRepository));
	request.appendOctetString(Filesystem::ObjectPath(targetFileName));
	MessageParser::execute(request);
}

/**
 * Executes a TC[23,16] suspend, TC[23,17] resume or TC[23,18] abort file copy operations request
 */
static void requestFileCopyOperations(FileManagementService::MessageType messageType, std::initializer_list<FileCopyOperationId> operationIds) {
	Message request(FileManagementService::ServiceType, messageType, Message::TC, 0);
	request.appendUint8(static_cast<uint8_t>(operationIds.size()));
	for (const FileCopyOperationId operationId: operationIds) {
		request.append<FileCopyOperationId>(operationId);
	}
	MessageParser::execute(request);
}

/**
 * Executes a TC[23,19], TC[23,20] or TC[23,21] request for the file copy operations involving @p repositoryPath
 */
static void requestFileCopyOperationsInPath(FileManagementService::MessageType messageType, const char* repositoryPath) {
	Message request(FileManagementService::ServiceType, messageType, Message::TC, 0);
	request.appendOctetString(Filesystem::ObjectPath(repositoryPath));
	MessageParser::execute(request);
}

/**
 * Registers a copy operation without a request or a file, and moves it to @p state
 */
static FileManagementService::FileCopyOperation& registerFileCopyOperation(FileCopyOperationId operationId,
                                                                           FileManagementService::FileCopyOperation::State state,
                                                                           const char* sourcePath = SourceFilePath,
                                                                           const char* targetPath = TargetFilePath) {
	const Message request(FileManagementService::ServiceType, FileManagementService::MessageType::CopyFile, Message::TC, 0);
	REQUIRE(Services.fileManagement.addFileCopyOperation(operationId, sourcePath, targetPath, FileManagementService::FileCopyOperation::Type::COPY, request).has_value());
	auto* operation = Services.fileManagement.findFileCopyOperation(operationId);
	REQUIRE(operation != nullptr);
	if (state != FileManagementService::FileCopyOperation::State::PENDING) {
		REQUIRE(operation->setState(state));
	}
	return *operation;
}

TEST_CASE("Copy a file TC[23,14]", "[service][st23]") {
	constexpr int expectedErrors = 1;
	ServiceTests::reset();
	createCopiedFile();

	SECTION("The file is copied") {
		requestFileCopyOperation(FileManagementService::MessageType::CopyFile, OperationId);
		CHECK(ServiceTests::hasNoErrors());
		CHECK(Services.fileManagement.findFileCopyOperation(OperationId) != nullptr);
		Filesystem::runFileCopyTask();
		CHECK(ServiceTests::hasNoErrors());
		REQUIRE(ServiceTests::hasOneMessage());
		CHECK(ServiceTests::get(0).messageType == RequestVerificationService::MessageType::SuccessfulCompletionOfExecution);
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
		REQUIRE(Filesystem::lockFile(SourceFilePath).has_value());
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

	SECTION("A locked file can't be moved") {
		REQUIRE(Filesystem::lockFile(SourceFilePath).has_value());
		requestFileCopyOperation(FileManagementService::MessageType::MoveFile, OperationId);
		CHECK(ServiceTests::countErrors() == expectedErrors);
		CHECK(ServiceTests::thrownError(ErrorHandler::ExecutionStartErrorType::FileCopyOperationRequestedOnLockedFile));
		CHECK(fs::exists(SourceFilePath));
		CHECK(Services.fileManagement.findFileCopyOperation(OperationId) == nullptr);
	}

	SECTION("A file locked after the request isn't moved") {
		requestFileCopyOperation(FileManagementService::MessageType::MoveFile, OperationId);
		REQUIRE(ServiceTests::hasNoErrors());
		REQUIRE(Filesystem::lockFile(SourceFilePath).has_value());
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
		CHECK_FALSE(fs::exists(TargetFilePath));
		fs::remove_all("st23");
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

TEST_CASE("Suspend/Resume/Abort operations in path TC[23,19-21]", "[service][st23]") {
	using State = FileManagementService::FileCopyOperation::State;
	constexpr const char* otherSourcePath = "other/source/file";
	constexpr const char* otherTargetPath = "other/destination/file";
	ServiceTests::reset();

	SECTION("Suspend operations in path") {
		constexpr const char* secondSourcePath = "st23/source/file2";
		constexpr const char* secondTargetPath = "st23/destination/file2";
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
		constexpr int abortedOperations = 1;
		registerFileCopyOperation(OperationId, State::IN_PROGRESS);
		auto& otherOperation = registerFileCopyOperation(SecondOperationId, State::IN_PROGRESS, otherSourcePath, otherTargetPath);
		requestFileCopyOperationsInPath(FileManagementService::MessageType::AbortFileCopyOperationInPath, SourceRepository);
		CHECK(ServiceTests::countErrors() == abortedOperations);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::ExecutionCompletionErrorType::FileCopyOperationAborted) == abortedOperations);
		CHECK(Services.fileManagement.findFileCopyOperation(OperationId) == nullptr);
		CHECK(otherOperation.state == State::IN_PROGRESS);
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
		constexpr const char* repositoryWithSlashes = "/st23/source/";
		constexpr const char* rootRepository = "/";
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
	}

	SECTION("Interval too large") {
		constexpr uint16_t tooLongIntervalMs = FileManagementService::MaxFileCopyReportingIntervalMs + 1;
		enablePeriodicReporting(tooLongIntervalMs);
		CHECK(ServiceTests::countErrors() == expectedErrors);
		CHECK(ServiceTests::thrownError(ErrorHandler::ExecutionStartErrorType::InvalidReportingInterval));
		CHECK(Services.fileManagement.getFileCopyReportingIntervalMs() == FileManagementService::DefaultFileCopyReportingIntervalMs);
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
