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

TEST_CASE("Copy a file TC[23,14], service st23", "[service][st23]") {
    Filesystem::initializeFileSystems();

    auto createFile = [](const char* path, const char* data = "") {
        std::ofstream f(path);
        f << data;
    };

    SECTION("Good scenario - successful execution notification") {
        ServiceTests::reset();
        fs::remove_all("st23");
        fs::remove_all("remote");
        fs::create_directories("st23/source");
        fs::create_directories("st23/destination");
        createFile("st23/source/file", "data");
        fs::remove("st23/destination/file");
        Message message(FileManagementService::ServiceType, FileManagementService::MessageType::CopyFile, Message::TC, 0);
        message.appendUint16(1);
        String<ECSSTCRequestStringSize> sourceRepo = "st23/source";
        String<ECSSTCRequestStringSize> sourceFile = "file";
        String<ECSSTCRequestStringSize> destRepo   = "st23/destination";
        message.appendOctetString(sourceRepo);
        message.appendOctetString(sourceFile);
        message.appendOctetString(destRepo);
        message.appendOctetString(sourceFile);
        MessageParser::execute(message);
        CHECK(ServiceTests::countErrors() == 0);
        Filesystem::runFileCopyTask();
        CHECK(fs::exists("st23/source/file"));
        CHECK(fs::exists("st23/destination/file"));
    }

    SECTION("Copy operation ID is in use") {
        ServiceTests::reset();
        fs::remove_all("st23");
        fs::remove_all("remote");
        fs::create_directories("st23/source");
        fs::create_directories("st23/destination");
        createFile("st23/source/file", "data");
        Message message1(FileManagementService::ServiceType, FileManagementService::MessageType::CopyFile, Message::TC, 0);
        message1.appendUint16(100);
        String<ECSSTCRequestStringSize> sourceRepo = "st23/source";
        String<ECSSTCRequestStringSize> sourceFile = "file";
        String<ECSSTCRequestStringSize> destRepo   = "st23/destination";
        message1.appendOctetString(sourceRepo);
        message1.appendOctetString(sourceFile);
        message1.appendOctetString(destRepo);
        message1.appendOctetString(sourceFile);
        MessageParser::execute(message1);
        CHECK(ServiceTests::countErrors() == 0);
        Message message2(FileManagementService::ServiceType, FileManagementService::MessageType::CopyFile, Message::TC, 0);
        message2.appendUint16(100);
        message2.appendOctetString(sourceRepo);
        message2.appendOctetString(sourceFile);
        message2.appendOctetString(destRepo);
        message2.appendOctetString(sourceFile);
        MessageParser::execute(message2);
        CHECK(ServiceTests::countErrors() == 1);
        CHECK(ServiceTests::thrownError(ErrorHandler::ExecutionStartErrorType::FileCopyOperationIdAlreadyInUse));
        Filesystem::runFileCopyTask();
    }

    SECTION("Invalid source directory path - fails at START verification") {
        ServiceTests::reset();
        fs::remove_all("st23");
        fs::remove_all("remote");
        fs::create_directories("st23/source");
        fs::create_directories("st23/destination");
        Message message(FileManagementService::ServiceType, FileManagementService::MessageType::CopyFile, Message::TC, 0);
        message.appendUint16(2);
        String<ECSSTCRequestStringSize> sourceRepo = "st23/source";
        String<ECSSTCRequestStringSize> sourceFile = "file---";
        String<ECSSTCRequestStringSize> destRepo   = "st23/destination";
        message.appendOctetString(sourceRepo);
        message.appendOctetString(sourceFile);
        message.appendOctetString(destRepo);
        message.appendOctetString(sourceFile);
        MessageParser::execute(message);
        CHECK(ServiceTests::countErrors() == 1);
        CHECK(ServiceTests::thrownError(ErrorHandler::ExecutionStartErrorType::ObjectPathIsInvalid));
    }

    SECTION("Remote to remote - fails at START verification") {
        ServiceTests::reset();
        fs::remove_all("st23");
        fs::remove_all("remote");
        fs::create_directories("remote/source");
        fs::create_directories("remote/destination");
        createFile("remote/source/file", "data");
        Message message(FileManagementService::ServiceType, FileManagementService::MessageType::CopyFile, Message::TC, 0);
        message.appendUint16(3);
        String<ECSSTCRequestStringSize> sourceRepo = "remote/source";
        String<ECSSTCRequestStringSize> sourceFile = "file";
        String<ECSSTCRequestStringSize> destRepo   = "remote/destination";
        message.appendOctetString(sourceRepo);
        message.appendOctetString(sourceFile);
        message.appendOctetString(destRepo);
        message.appendOctetString(sourceFile);
        MessageParser::execute(message);
        CHECK(ServiceTests::countErrors() == 1);
        CHECK(ServiceTests::thrownError(ErrorHandler::ExecutionStartErrorType::FileCopyOperationRequestedFromRemoteToRemoteRepository));
    }

    SECTION("Locked file - can be copied") {
        ServiceTests::reset();
        fs::remove_all("st23");
        fs::remove_all("remote");
        fs::create_directories("st23/source");
        fs::create_directories("st23/destination");
        createFile("st23/source/lockedFile", "data");
        Message lockFileMessage(FileManagementService::ServiceType, FileManagementService::MessageType::LockFile, Message::TC, 0);
        String<ECSSTCRequestStringSize> repo       = "st23/source";
        String<ECSSTCRequestStringSize> lockedFile = "lockedFile";
        lockFileMessage.appendOctetString(repo);
        lockFileMessage.appendOctetString(lockedFile);
        MessageParser::execute(lockFileMessage);
        Message message(FileManagementService::ServiceType, FileManagementService::MessageType::CopyFile, Message::TC, 0);
        message.appendUint16(4);
        String<ECSSTCRequestStringSize> sourceRepo = "st23/source";
        String<ECSSTCRequestStringSize> sourceFile = "lockedFile";
        String<ECSSTCRequestStringSize> destRepo   = "st23/destination";
        message.appendOctetString(sourceRepo);
        message.appendOctetString(sourceFile);
        message.appendOctetString(destRepo);
        message.appendOctetString(sourceFile);
        MessageParser::execute(message);
        Filesystem::runFileCopyTask();
        CHECK(ServiceTests::hasNoErrors());
        CHECK(fs::exists("st23/destination/lockedFile"));
    }

    SECTION("File bigger than one chunk") {
        constexpr uint16_t operationId = 5;
        constexpr size_t fileSize = 3000;
        ServiceTests::reset();
        fs::remove_all("st23");
        fs::create_directories("st23/source");
        fs::create_directories("st23/destination");
        createFile("st23/source/file", std::string(fileSize, 'x').c_str());
        Message message(FileManagementService::ServiceType, FileManagementService::MessageType::CopyFile, Message::TC, 0);
        message.appendUint16(operationId);
        String<ECSSTCRequestStringSize> sourceRepo = "st23/source";
        String<ECSSTCRequestStringSize> sourceFile = "file";
        String<ECSSTCRequestStringSize> destRepo   = "st23/destination";
        message.appendOctetString(sourceRepo);
        message.appendOctetString(sourceFile);
        message.appendOctetString(destRepo);
        message.appendOctetString(sourceFile);
        MessageParser::execute(message);
        Filesystem::runFileCopyTask();
        CHECK(ServiceTests::hasNoErrors());
        REQUIRE(ServiceTests::hasOneMessage());
        CHECK(ServiceTests::get(0).messageType == RequestVerificationService::MessageType::SuccessfulCompletionOfExecution);
        CHECK(fs::file_size("st23/destination/file") == fileSize);
        CHECK(Services.fileManagement.findFileCopyOperation(operationId) == nullptr);
    }

    SECTION("Destination file already exists - fails at COMPLETION verification") {
        ServiceTests::reset();
        fs::remove_all("st23");
        fs::remove_all("remote");
        fs::create_directories("st23/source");
        fs::create_directories("st23/destination");
        createFile("st23/source/file", "src-data");
        createFile("st23/destination/file", "dest-data");
        Message message(FileManagementService::ServiceType, FileManagementService::MessageType::CopyFile, Message::TC, 0);
        message.appendUint16(10);
        String<ECSSTCRequestStringSize> sourceRepo = "st23/source";
        String<ECSSTCRequestStringSize> sourceFile = "file";
        String<ECSSTCRequestStringSize> destRepo   = "st23/destination";
        message.appendOctetString(sourceRepo);
        message.appendOctetString(sourceFile);
        message.appendOctetString(destRepo);
        message.appendOctetString(sourceFile);
        MessageParser::execute(message);
        Filesystem::runFileCopyTask();
        CHECK(ServiceTests::countErrors() == 1);
        CHECK(ServiceTests::thrownError(ErrorHandler::ExecutionCompletionErrorType::DestinationFileAlreadyExists));
        CHECK(fs::exists("st23/source/file"));
        CHECK(fs::exists("st23/destination/file"));
    }

    SECTION("Path longer than an operation stores - fails at START verification") {
        constexpr uint16_t operationId = 11;
        constexpr int expectedErrors = 1;
        ServiceTests::reset();
        fs::remove_all("st23");
        fs::create_directories("st23/source");
        fs::create_directories("st23/destination");
        const String<ECSSTCRequestStringSize> sourceRepo = "st23/source";
        const std::string longFileName(Filesystem::ObjectPathSize - sourceRepo.size(), 'f');
        createFile(("st23/source/" + longFileName).c_str(), "data");
        const String<Filesystem::ObjectPathSize> sourceFile = longFileName.c_str();
        const String<ECSSTCRequestStringSize> destRepo = "st23/destination";
        const String<ECSSTCRequestStringSize> destFile = "file";
        Message message(FileManagementService::ServiceType, FileManagementService::MessageType::CopyFile, Message::TC, 0);
        message.appendUint16(operationId);
        message.appendOctetString(sourceRepo);
        message.appendOctetString(sourceFile);
        message.appendOctetString(destRepo);
        message.appendOctetString(destFile);
        MessageParser::execute(message);
        CHECK(ServiceTests::countErrors() == expectedErrors);
        CHECK(ServiceTests::thrownError(ErrorHandler::ExecutionStartErrorType::ObjectPathIsInvalid));
        CHECK(Services.fileManagement.findFileCopyOperation(operationId) == nullptr);
    }

    fs::remove_all("st23");
    fs::remove_all("remote");
}

TEST_CASE("Move a file TC[23,15], service st23", "[service][st23]") {
    Filesystem::initializeFileSystems();

    auto createFile = [](const char* path, const char* data = "") {
        std::ofstream f(path);
        f << data;
    };

    SECTION("Good scenario - successful execution notification") {
        ServiceTests::reset();
        fs::remove_all("st23");
        fs::create_directories("st23/source");
        fs::create_directories("st23/destination");
        createFile("st23/source/file", "data");
        Message message(FileManagementService::ServiceType, FileManagementService::MessageType::MoveFile, Message::TC, 0);
        message.appendUint16(1);
        String<ECSSTCRequestStringSize> sourceRepo = "st23/source";
        String<ECSSTCRequestStringSize> sourceFile = "file";
        String<ECSSTCRequestStringSize> destRepo = "st23/destination";
        message.appendOctetString(sourceRepo);
        message.appendOctetString(sourceFile);
        message.appendOctetString(destRepo);
        message.appendOctetString(sourceFile);
        MessageParser::execute(message);
		Filesystem::runFileCopyTask();
		CHECK(ServiceTests::countErrors() == 0);
		CHECK(fs::exists("st23/destination/file"));
		CHECK(!fs::exists("st23/source/file"));
	}

    SECTION("Move operation ID is in use") {
        ServiceTests::reset();
        fs::remove_all("st23");
        fs::create_directories("st23/source");
        fs::create_directories("st23/destination");
        createFile("st23/source/file", "data");
        fs::remove("st23/destination/file");
        Message message1(FileManagementService::ServiceType, FileManagementService::MessageType::MoveFile, Message::TC, 0);
        message1.appendUint16(100);
        String<ECSSTCRequestStringSize> sourceRepo = "st23/source";
        String<ECSSTCRequestStringSize> sourceFile = "file";
        String<ECSSTCRequestStringSize> destRepo = "st23/destination";
        message1.appendOctetString(sourceRepo);
        message1.appendOctetString(sourceFile);
        message1.appendOctetString(destRepo);
        message1.appendOctetString(sourceFile);
        MessageParser::execute(message1);
        Message message2(FileManagementService::ServiceType, FileManagementService::MessageType::MoveFile, Message::TC, 0);
        message2.appendUint16(100);
        message2.appendOctetString(sourceRepo);
        message2.appendOctetString(sourceFile);
        message2.appendOctetString(destRepo);
        message2.appendOctetString(sourceFile);
        MessageParser::execute(message2);
        CHECK(ServiceTests::countErrors() == 1);
        CHECK(ServiceTests::thrownError(ErrorHandler::ExecutionStartErrorType::FileCopyOperationIdAlreadyInUse));
        Filesystem::runFileCopyTask();
    }

    SECTION("Locked file - fails at START verification") {
        constexpr int expectedErrors = 1;
        constexpr uint16_t operationId = 12;
        ServiceTests::reset();
        fs::remove_all("st23");
        fs::create_directories("st23/source");
        fs::create_directories("st23/destination");
        createFile("st23/source/lockedFile", "data");
        Message lockFileMessage(FileManagementService::ServiceType, FileManagementService::MessageType::LockFile, Message::TC, 0);
        String<ECSSTCRequestStringSize> sourceRepo = "st23/source";
        String<ECSSTCRequestStringSize> sourceFile = "lockedFile";
        String<ECSSTCRequestStringSize> destRepo   = "st23/destination";
        lockFileMessage.appendOctetString(sourceRepo);
        lockFileMessage.appendOctetString(sourceFile);
        MessageParser::execute(lockFileMessage);
        Message message(FileManagementService::ServiceType, FileManagementService::MessageType::MoveFile, Message::TC, 0);
        message.appendUint16(operationId);
        message.appendOctetString(sourceRepo);
        message.appendOctetString(sourceFile);
        message.appendOctetString(destRepo);
        message.appendOctetString(sourceFile);
        MessageParser::execute(message);
        CHECK(ServiceTests::countErrors() == expectedErrors);
        CHECK(ServiceTests::thrownError(ErrorHandler::ExecutionStartErrorType::FileCopyOperationRequestedOnLockedFile));
        CHECK(fs::exists("st23/source/lockedFile"));
    }

    SECTION("Destination file already exists - fails at COMPLETION verification") {
        ServiceTests::reset();
        fs::remove_all("st23");
        fs::create_directories("st23/source");
        fs::create_directories("st23/destination");
        createFile("st23/source/file", "src-data");
        createFile("st23/destination/file", "src-data");
        constexpr uint16_t operationId = 11;
        Message message(FileManagementService::ServiceType, FileManagementService::MessageType::MoveFile, Message::TC, 0);
        message.appendUint16(operationId);
        String<ECSSTCRequestStringSize> sourceRepo = "st23/source";
        String<ECSSTCRequestStringSize> sourceFile = "file";
        String<ECSSTCRequestStringSize> destRepo   = "st23/destination";
        message.appendOctetString(sourceRepo);
        message.appendOctetString(sourceFile);
        message.appendOctetString(destRepo);
        message.appendOctetString(sourceFile);
        MessageParser::execute(message);
        Filesystem::runFileCopyTask();
        CHECK(ServiceTests::countErrors() == 1);
        CHECK(ServiceTests::thrownError(ErrorHandler::ExecutionCompletionErrorType::DestinationFileAlreadyExists));
        CHECK(fs::exists("st23/source/file"));
        CHECK(fs::exists("st23/destination/file"));
    }

    fs::remove_all("st23");
}

TEST_CASE("Suspend file copy operations TC[23,16]", "[service][st23]") {
    SECTION("Suspend single operation by ID") {
        ServiceTests::reset();
    	Message dummyMessage(FileManagementService::ServiceType, FileManagementService::MessageType::CopyFile, Message::TC, 0);
        Services.fileManagement.addFileCopyOperation(100, "source/file", "dest/file",
        	FileManagementService::FileCopyOperation::Type::COPY, dummyMessage);
        auto* op = Services.fileManagement.findFileCopyOperation(100);
        REQUIRE(op != nullptr);
        op->setState(FileManagementService::FileCopyOperation::State::IN_PROGRESS);
        Message message(FileManagementService::ServiceType, FileManagementService::MessageType::SuspendFileCopyOperation, Message::TC, 0);
        message.appendUint8(1);
        message.appendUint16(100);
        MessageParser::execute(message);
        CHECK(ServiceTests::countErrors() == 0);
        CHECK(op->state == FileManagementService::FileCopyOperation::State::ON_HOLD);
    }

    SECTION("Suspend multiple operations") {
        ServiceTests::reset();
    	Message dummyMessage(FileManagementService::ServiceType,FileManagementService::MessageType::CopyFile, Message::TC, 0);
        Services.fileManagement.addFileCopyOperation(101, "source/file1", "dest/file1",
                                                      FileManagementService::FileCopyOperation::Type::COPY, dummyMessage);
        Services.fileManagement.addFileCopyOperation(102, "source/file2", "dest/file2",
                                                      FileManagementService::FileCopyOperation::Type::COPY, dummyMessage);
        auto* op1 = Services.fileManagement.findFileCopyOperation(101);
        auto* op2 = Services.fileManagement.findFileCopyOperation(102);
        op1->setState(FileManagementService::FileCopyOperation::State::IN_PROGRESS);
        op2->setState(FileManagementService::FileCopyOperation::State::IN_PROGRESS);
        Message message(FileManagementService::ServiceType, FileManagementService::MessageType::SuspendFileCopyOperation, Message::TC, 0);
        message.appendUint8(2);
        message.appendUint16(101);
        message.appendUint16(102);
        MessageParser::execute(message);
        CHECK(ServiceTests::countErrors() == 0);
        CHECK(op1->state == FileManagementService::FileCopyOperation::State::ON_HOLD);
        CHECK(op2->state == FileManagementService::FileCopyOperation::State::ON_HOLD);
    }

    SECTION("Suspend non-existent operation") {
        ServiceTests::reset();
        Message message(FileManagementService::ServiceType, FileManagementService::MessageType::SuspendFileCopyOperation, Message::TC, 0);
        message.appendUint8(1);
        message.appendUint16(999);
        MessageParser::execute(message);
        CHECK(ServiceTests::countErrors() == 1);
        CHECK(ServiceTests::thrownError(ErrorHandler::ExecutionStartErrorType::FileCopyOperationIdNotFound));
    }

    SECTION("Suspend operation 0 when no operation exists") {
        constexpr uint8_t operationCount = 1;
        constexpr uint16_t operationId = 0;
        constexpr int expectedErrors = 1;
        ServiceTests::reset();
        Message message(FileManagementService::ServiceType, FileManagementService::MessageType::SuspendFileCopyOperation, Message::TC, 0);
        message.appendUint8(operationCount);
        message.appendUint16(operationId);
        MessageParser::execute(message);
        CHECK(ServiceTests::countErrors() == expectedErrors);
        CHECK(ServiceTests::thrownError(ErrorHandler::ExecutionStartErrorType::FileCopyOperationIdNotFound));
    }

    SECTION("Suspend a copy that hasn't started") {
        constexpr uint8_t operationCount = 1;
        constexpr uint16_t operationId = 103;
        Filesystem::initializeFileSystems();
        ServiceTests::reset();
        fs::remove_all("st23");
        fs::create_directories("st23/source");
        fs::create_directories("st23/destination");
        std::ofstream("st23/source/file").close();
        Message copyMessage(FileManagementService::ServiceType, FileManagementService::MessageType::CopyFile, Message::TC, 0);
        copyMessage.appendUint16(operationId);
        String<ECSSTCRequestStringSize> sourceRepo = "st23/source";
        String<ECSSTCRequestStringSize> sourceFile = "file";
        String<ECSSTCRequestStringSize> destRepo   = "st23/destination";
        copyMessage.appendOctetString(sourceRepo);
        copyMessage.appendOctetString(sourceFile);
        copyMessage.appendOctetString(destRepo);
        copyMessage.appendOctetString(sourceFile);
        MessageParser::execute(copyMessage);

        Message suspendMessage(FileManagementService::ServiceType, FileManagementService::MessageType::SuspendFileCopyOperation, Message::TC, 0);
        suspendMessage.appendUint8(operationCount);
        suspendMessage.appendUint16(operationId);
        MessageParser::execute(suspendMessage);
        CHECK(Services.fileManagement.findFileCopyOperation(operationId)->state == FileManagementService::FileCopyOperation::State::ON_HOLD);
        Filesystem::runFileCopyTask();
        CHECK_FALSE(fs::exists("st23/destination/file"));

        Message resumeMessage(FileManagementService::ServiceType, FileManagementService::MessageType::ResumeFileCopyOperation, Message::TC, 0);
        resumeMessage.appendUint8(operationCount);
        resumeMessage.appendUint16(operationId);
        MessageParser::execute(resumeMessage);
        CHECK(Services.fileManagement.findFileCopyOperation(operationId)->state == FileManagementService::FileCopyOperation::State::PENDING);
        Filesystem::runFileCopyTask();
        CHECK(ServiceTests::hasNoErrors());
        CHECK(fs::exists("st23/destination/file"));
        CHECK(Services.fileManagement.findFileCopyOperation(operationId) == nullptr);
        fs::remove_all("st23");
    }
}

TEST_CASE("Resume file copy operations TC[23,17]", "[service][st23]") {
    SECTION("Resume single operation") {
        ServiceTests::reset();
    	Message dummyMessage(FileManagementService::ServiceType, FileManagementService::MessageType::CopyFile, Message::TC, 0);
        Services.fileManagement.addFileCopyOperation(200, "source/file", "dest/file",
                                                      FileManagementService::FileCopyOperation::Type::COPY, dummyMessage);
        auto* op = Services.fileManagement.findFileCopyOperation(200);
        op->setState(FileManagementService::FileCopyOperation::State::IN_PROGRESS);
        CHECK(op->state == FileManagementService::FileCopyOperation::State::IN_PROGRESS);
        op->setState(FileManagementService::FileCopyOperation::State::ON_HOLD);
        CHECK(op->state == FileManagementService::FileCopyOperation::State::ON_HOLD);
        Message message(FileManagementService::ServiceType, FileManagementService::MessageType::ResumeFileCopyOperation, Message::TC, 0);
        message.appendUint8(1);
        message.appendUint16(200);
        MessageParser::execute(message);
        CHECK(ServiceTests::countErrors() == 0);
        CHECK(op->state == FileManagementService::FileCopyOperation::State::PENDING);
    }

    SECTION("Resume multiple operations") {
        ServiceTests::reset();
    	Message dummyMessage(FileManagementService::ServiceType, FileManagementService::MessageType::CopyFile, Message::TC, 0);
        Services.fileManagement.addFileCopyOperation(201, "source/file1", "dest/file1",
                                                      FileManagementService::FileCopyOperation::Type::COPY, dummyMessage);
        Services.fileManagement.addFileCopyOperation(202, "source/file2", "dest/file2",
                                                      FileManagementService::FileCopyOperation::Type::COPY, dummyMessage);
        auto* op1 = Services.fileManagement.findFileCopyOperation(201);
        auto* op2 = Services.fileManagement.findFileCopyOperation(202);
        op1->setState(FileManagementService::FileCopyOperation::State::IN_PROGRESS);
        op1->setState(FileManagementService::FileCopyOperation::State::ON_HOLD);
        op2->setState(FileManagementService::FileCopyOperation::State::IN_PROGRESS);
        op2->setState(FileManagementService::FileCopyOperation::State::ON_HOLD);
        Message message(FileManagementService::ServiceType, FileManagementService::MessageType::ResumeFileCopyOperation, Message::TC, 0);
        message.appendUint8(2);
        message.appendUint16(201);
        message.appendUint16(202);
        MessageParser::execute(message);
        CHECK(ServiceTests::countErrors() == 0);
        CHECK(op1->state == FileManagementService::FileCopyOperation::State::PENDING);
        CHECK(op2->state == FileManagementService::FileCopyOperation::State::PENDING);
    }

    SECTION("Resumed operation completes") {
        constexpr uint8_t operationCount = 1;
        constexpr uint16_t operationId = 203;
        constexpr uint32_t totalBytes = 3000;
        ServiceTests::reset();
    	Message dummyMessage(FileManagementService::ServiceType, FileManagementService::MessageType::CopyFile, Message::TC, 0);
        Services.fileManagement.addFileCopyOperation(operationId, "st23/source/file", "st23/dest/file",
                                                      FileManagementService::FileCopyOperation::Type::COPY, dummyMessage);
        auto* op = Services.fileManagement.findFileCopyOperation(operationId);
        op->setState(FileManagementService::FileCopyOperation::State::IN_PROGRESS);
        Message suspendMessage(FileManagementService::ServiceType, FileManagementService::MessageType::SuspendFileCopyOperation, Message::TC, 0);
        suspendMessage.appendUint8(operationCount);
        suspendMessage.appendUint16(operationId);
        MessageParser::execute(suspendMessage);
        Message resumeMessage(FileManagementService::ServiceType, FileManagementService::MessageType::ResumeFileCopyOperation, Message::TC, 0);
        resumeMessage.appendUint8(operationCount);
        resumeMessage.appendUint16(operationId);
        MessageParser::execute(resumeMessage);
        CHECK(op->state == FileManagementService::FileCopyOperation::State::PENDING);
        CHECK(Services.fileManagement.updateOperationProgress(operationId, totalBytes, totalBytes).has_value());
        CHECK(op->state == FileManagementService::FileCopyOperation::State::COMPLETED);
        CHECK(ServiceTests::hasNoErrors());
    }

    SECTION("Resume operation 0 when no operation exists") {
        constexpr uint8_t operationCount = 1;
        constexpr uint16_t operationId = 0;
        constexpr int expectedErrors = 1;
        ServiceTests::reset();
        Message message(FileManagementService::ServiceType, FileManagementService::MessageType::ResumeFileCopyOperation, Message::TC, 0);
        message.appendUint8(operationCount);
        message.appendUint16(operationId);
        MessageParser::execute(message);
        CHECK(ServiceTests::countErrors() == expectedErrors);
        CHECK(ServiceTests::thrownError(ErrorHandler::ExecutionStartErrorType::FileCopyOperationIdNotFound));
    }
}


TEST_CASE("Abort file copy operations TC[23,18]", "[service][st23]") {
    SECTION("Abort single operation") {
        ServiceTests::reset();
    	Message dummyMessage(FileManagementService::ServiceType, FileManagementService::MessageType::CopyFile, Message::TC, 0);
        Services.fileManagement.addFileCopyOperation(300, "source/file", "dest/file",
                                                      FileManagementService::FileCopyOperation::Type::COPY, dummyMessage);
        auto* op = Services.fileManagement.findFileCopyOperation(300);
        op->setState(FileManagementService::FileCopyOperation::State::IN_PROGRESS);
        Message message(FileManagementService::ServiceType, FileManagementService::MessageType::AbortFileCopyOperation, Message::TC, 0);
        message.appendUint8(1);
        message.appendUint16(300);
        MessageParser::execute(message);
        constexpr int abortedOperations = 1;
        CHECK(ServiceTests::countErrors() == abortedOperations);
        CHECK(ServiceTests::countThrownErrors(ErrorHandler::ExecutionCompletionErrorType::FileCopyOperationAborted) == abortedOperations);
        REQUIRE(ServiceTests::hasOneMessage());
        CHECK(ServiceTests::get(0).messageType == RequestVerificationService::MessageType::FailedCompletionOfExecution);
        CHECK(Services.fileManagement.findFileCopyOperation(300) == nullptr);
    }

    SECTION("Abort multiple operations") {
        ServiceTests::reset();
    	Message dummyMessage(FileManagementService::ServiceType, FileManagementService::MessageType::CopyFile, Message::TC, 0);
        Services.fileManagement.addFileCopyOperation(301, "source/file1", "dest/file1",
                                                      FileManagementService::FileCopyOperation::Type::COPY, dummyMessage);
        Services.fileManagement.addFileCopyOperation(302, "source/file2", "dest/file2",
                                                      FileManagementService::FileCopyOperation::Type::COPY, dummyMessage);
        Services.fileManagement.findFileCopyOperation(301)->setState(
            FileManagementService::FileCopyOperation::State::IN_PROGRESS);
        Services.fileManagement.findFileCopyOperation(302)->setState(
            FileManagementService::FileCopyOperation::State::IN_PROGRESS);
        Message message(FileManagementService::ServiceType, FileManagementService::MessageType::AbortFileCopyOperation, Message::TC, 0);
        message.appendUint8(2);
        message.appendUint16(301);
        message.appendUint16(302);
        MessageParser::execute(message);
        constexpr int abortedOperations = 2;
        CHECK(ServiceTests::countErrors() == abortedOperations);
        CHECK(ServiceTests::countThrownErrors(ErrorHandler::ExecutionCompletionErrorType::FileCopyOperationAborted) == abortedOperations);
        CHECK(Services.fileManagement.findFileCopyOperation(301) == nullptr);
        CHECK(Services.fileManagement.findFileCopyOperation(302) == nullptr);
    }

    SECTION("Abort a copy that hasn't started") {
        constexpr uint8_t operationCount = 1;
        constexpr uint16_t operationId = 303;
        constexpr int abortedOperations = 1;
        Filesystem::initializeFileSystems();
        ServiceTests::reset();
        fs::remove_all("st23");
        fs::create_directories("st23/source");
        fs::create_directories("st23/destination");
        std::ofstream("st23/source/file").close();
        Message copyMessage(FileManagementService::ServiceType, FileManagementService::MessageType::CopyFile, Message::TC, 0);
        copyMessage.appendUint16(operationId);
        String<ECSSTCRequestStringSize> sourceRepo = "st23/source";
        String<ECSSTCRequestStringSize> sourceFile = "file";
        String<ECSSTCRequestStringSize> destRepo   = "st23/destination";
        copyMessage.appendOctetString(sourceRepo);
        copyMessage.appendOctetString(sourceFile);
        copyMessage.appendOctetString(destRepo);
        copyMessage.appendOctetString(sourceFile);
        MessageParser::execute(copyMessage);

        Message abortMessage(FileManagementService::ServiceType, FileManagementService::MessageType::AbortFileCopyOperation, Message::TC, 0);
        abortMessage.appendUint8(operationCount);
        abortMessage.appendUint16(operationId);
        MessageParser::execute(abortMessage);
        Filesystem::runFileCopyTask();
        CHECK(ServiceTests::countThrownErrors(ErrorHandler::ExecutionCompletionErrorType::FileCopyOperationAborted) == abortedOperations);
        REQUIRE(ServiceTests::hasOneMessage());
        CHECK(ServiceTests::get(0).messageType == RequestVerificationService::MessageType::FailedCompletionOfExecution);
        CHECK_FALSE(fs::exists("st23/destination/file"));
        fs::remove_all("st23");
    }
}

TEST_CASE("Suspend/Resume/Abort operations in path TC[23,19-21]", "[service][st23]") {
    SECTION("Suspend operations in path") {
        ServiceTests::reset();
    	Message dummyMessage(FileManagementService::ServiceType, FileManagementService::MessageType::CopyFile, Message::TC, 0);
        Services.fileManagement.addFileCopyOperation(400, "st23/source/file1", "st23/dest/file1",
                                                      FileManagementService::FileCopyOperation::Type::COPY, dummyMessage);
        Services.fileManagement.addFileCopyOperation(401, "st23/source/file2", "st23/dest/file2",
                                                      FileManagementService::FileCopyOperation::Type::COPY, dummyMessage);
        Services.fileManagement.addFileCopyOperation(402, "other/source/file", "other/dest/file",
                                                      FileManagementService::FileCopyOperation::Type::COPY, dummyMessage);
        auto* op1 = Services.fileManagement.findFileCopyOperation(400);
        auto* op2 = Services.fileManagement.findFileCopyOperation(401);
        auto* op3 = Services.fileManagement.findFileCopyOperation(402);
        op1->setState(FileManagementService::FileCopyOperation::State::IN_PROGRESS);
        op2->setState(FileManagementService::FileCopyOperation::State::IN_PROGRESS);
        op3->setState(FileManagementService::FileCopyOperation::State::IN_PROGRESS);
        Message message(FileManagementService::ServiceType, FileManagementService::MessageType::SuspendFileCopyOperationInPath, Message::TC, 0);
        String<ECSSTCRequestStringSize> repo = "st23/source";
        message.appendOctetString(repo);
        MessageParser::execute(message);
        CHECK(ServiceTests::countErrors() == 0);
        CHECK(op1->state == FileManagementService::FileCopyOperation::State::ON_HOLD);
        CHECK(op2->state == FileManagementService::FileCopyOperation::State::ON_HOLD);
        CHECK(op3->state == FileManagementService::FileCopyOperation::State::IN_PROGRESS);
    }

	SECTION("Resume operations in path") {
    	ServiceTests::reset();
    	Message dummyMessage(FileManagementService::ServiceType, FileManagementService::MessageType::CopyFile, Message::TC, 0);
    	Services.fileManagement.addFileCopyOperation(403, "st23/source/file1", "st23/dest/file1",
													  FileManagementService::FileCopyOperation::Type::COPY, dummyMessage);

    	auto* op = Services.fileManagement.findFileCopyOperation(403);
    	op->setState(FileManagementService::FileCopyOperation::State::IN_PROGRESS);
    	op->setState(FileManagementService::FileCopyOperation::State::ON_HOLD);
    	Message message(FileManagementService::ServiceType, FileManagementService::MessageType::ResumeFileCopyOperationInPath, Message::TC, 0);
    	String<ECSSTCRequestStringSize> repo = "st23/source";
    	message.appendOctetString(repo);
    	MessageParser::execute(message);
    	CHECK(ServiceTests::countErrors() == 0);
    	CHECK(op->state == FileManagementService::FileCopyOperation::State::PENDING);
    }

    SECTION("Abort operations in path - success") {
        ServiceTests::reset();
    	Message dummyMessage(FileManagementService::ServiceType, FileManagementService::MessageType::CopyFile, Message::TC, 0);
        Services.fileManagement.addFileCopyOperation(404, "st23/source/file1",
        	"st23/dest/file1", FileManagementService::FileCopyOperation::Type::COPY, dummyMessage);
        Services.fileManagement.findFileCopyOperation(404)->setState(FileManagementService::FileCopyOperation::State::IN_PROGRESS);
        Message message(FileManagementService::ServiceType, FileManagementService::MessageType::AbortFileCopyOperationInPath, Message::TC, 0);
        String<ECSSTCRequestStringSize> repo = "st23/source";
        message.appendOctetString(repo);
        MessageParser::execute(message);
        constexpr int abortedOperations = 1;
        CHECK(ServiceTests::countErrors() == abortedOperations);
        CHECK(ServiceTests::countThrownErrors(ErrorHandler::ExecutionCompletionErrorType::FileCopyOperationAborted) == abortedOperations);
        CHECK(Services.fileManagement.findFileCopyOperation(404) == nullptr);
    }

    SECTION("Abort operations in path - no active operations") {
        ServiceTests::reset();
        Message message(FileManagementService::ServiceType, FileManagementService::MessageType::AbortFileCopyOperationInPath, Message::TC, 0);
        String<ECSSTCRequestStringSize> repo = "empty/path";
        message.appendOctetString(repo);
        MessageParser::execute(message);
        CHECK(ServiceTests::countErrors() == 1);
        CHECK(ServiceTests::thrownError(ErrorHandler::ExecutionStartErrorType::NoActiveFileCopyOperationsFound));
    }

    SECTION("Abort operations in path - no operations in the path") {
        constexpr uint16_t operationId = 405;
        ServiceTests::reset();
        Message dummyMessage(FileManagementService::ServiceType, FileManagementService::MessageType::CopyFile, Message::TC, 0);
        Services.fileManagement.addFileCopyOperation(operationId, "st23/source/file", "st23/dest/file",
                                                      FileManagementService::FileCopyOperation::Type::COPY, dummyMessage);
        Message message(FileManagementService::ServiceType, FileManagementService::MessageType::AbortFileCopyOperationInPath, Message::TC, 0);
        String<ECSSTCRequestStringSize> repo = "other";
        message.appendOctetString(repo);
        MessageParser::execute(message);
        CHECK(ServiceTests::hasNoErrors());
        REQUIRE(Services.fileManagement.findFileCopyOperation(operationId) != nullptr);
        CHECK(Services.fileManagement.findFileCopyOperation(operationId)->state == FileManagementService::FileCopyOperation::State::PENDING);
    }

    SECTION("Repository paths match whole directory names") {
        using State = FileManagementService::FileCopyOperation::State;
        constexpr uint16_t insideOperationId = 406;
        constexpr uint16_t siblingOperationId = 407;
        constexpr uint16_t otherOperationId = 408;
        ServiceTests::reset();
        Message dummyMessage(FileManagementService::ServiceType, FileManagementService::MessageType::CopyFile, Message::TC, 0);
        Services.fileManagement.addFileCopyOperation(insideOperationId, "st23/source/file", "st23/dest/file",
                                                      FileManagementService::FileCopyOperation::Type::COPY, dummyMessage);
        Services.fileManagement.addFileCopyOperation(siblingOperationId, "st23/sourceExtra/file", "st23/destExtra/file",
                                                      FileManagementService::FileCopyOperation::Type::COPY, dummyMessage);
        Services.fileManagement.addFileCopyOperation(otherOperationId, "other/source/file", "other/dest/file",
                                                      FileManagementService::FileCopyOperation::Type::COPY, dummyMessage);

        Message suspendInRepository(FileManagementService::ServiceType, FileManagementService::MessageType::SuspendFileCopyOperationInPath, Message::TC, 0);
        String<ECSSTCRequestStringSize> repo = "/st23/source/";
        suspendInRepository.appendOctetString(repo);
        MessageParser::execute(suspendInRepository);
        CHECK(Services.fileManagement.findFileCopyOperation(insideOperationId)->state == State::ON_HOLD);
        CHECK(Services.fileManagement.findFileCopyOperation(siblingOperationId)->state == State::PENDING);
        CHECK(Services.fileManagement.findFileCopyOperation(otherOperationId)->state == State::PENDING);

        Message suspendInRoot(FileManagementService::ServiceType, FileManagementService::MessageType::SuspendFileCopyOperationInPath, Message::TC, 0);
        String<ECSSTCRequestStringSize> root = "/";
        suspendInRoot.appendOctetString(root);
        MessageParser::execute(suspendInRoot);
        CHECK(Services.fileManagement.findFileCopyOperation(siblingOperationId)->state == State::ON_HOLD);
        CHECK(Services.fileManagement.findFileCopyOperation(otherOperationId)->state == State::ON_HOLD);
        CHECK(ServiceTests::hasNoErrors());
    }
}

TEST_CASE("Periodic file copy status reporting TC[23,22-24]", "[service][st23]") {
    SECTION("Enable periodic reporting") {
        constexpr uint16_t reportingIntervalMs = 1000;
        ServiceTests::reset();
        Message message(FileManagementService::ServiceType, FileManagementService::MessageType::EnablePeriodicReportingOfFileCopy, Message::TC, 0);
        message.appendUint16(reportingIntervalMs);
        MessageParser::execute(message);
        CHECK(ServiceTests::countErrors() == 0);
        CHECK(Services.fileManagement.getPeriodicFileCopyReportingStatus());
        CHECK(Services.fileManagement.getFileCopyReportingIntervalMs() == reportingIntervalMs);
    }

    SECTION("Interval too small") {
        ServiceTests::reset();
        Message message(FileManagementService::ServiceType, FileManagementService::MessageType::EnablePeriodicReportingOfFileCopy, Message::TC, 0);
        message.appendUint16(50);
        MessageParser::execute(message);
        CHECK(ServiceTests::countErrors() == 1);
        CHECK(ServiceTests::thrownError(ErrorHandler::ExecutionStartErrorType::InvalidReportingInterval));
    }

    SECTION("Disable periodic reporting") {
        ServiceTests::reset();
        Message message(FileManagementService::ServiceType, FileManagementService::MessageType::DisablePeriodicReportingOfFileCopy, Message::TC, 0);
        MessageParser::execute(message);
        CHECK(ServiceTests::countErrors() == 0);
        CHECK_FALSE(Services.fileManagement.getPeriodicFileCopyReportingStatus());
    }
}

TEST_CASE("File copy status report TM[23,23]", "[service][st23]") {
	using State = FileManagementService::FileCopyOperation::State;
	constexpr uint16_t pendingOperationId = 500;
	constexpr uint16_t inProgressOperationId = 501;
	constexpr uint16_t onHoldOperationId = 502;
	constexpr uint8_t pendingStatus = 0;
	constexpr uint8_t inProgressStatus = 1;
	constexpr uint8_t ongoingOperations = 3;
	constexpr uint8_t noProgress = 0;
	ServiceTests::reset();
	Message dummyMessage(FileManagementService::ServiceType, FileManagementService::MessageType::CopyFile, Message::TC, 0);
	for (const uint16_t operationId: {pendingOperationId, inProgressOperationId, onHoldOperationId}) {
		REQUIRE(Services.fileManagement.addFileCopyOperation(operationId, "st23/source/file", "st23/dest/file",
		                                                     FileManagementService::FileCopyOperation::Type::COPY, dummyMessage)
		            .has_value());
	}
	Services.fileManagement.setOperationState(inProgressOperationId, State::IN_PROGRESS);
	Services.fileManagement.setOperationState(onHoldOperationId, State::ON_HOLD);

	Services.fileManagement.generateFileCopyStatusReport();
	REQUIRE(ServiceTests::hasOneMessage());
	Message report = ServiceTests::get(0);
	CHECK(report.messageType == FileManagementService::MessageType::FileCopyStatusReport);
	REQUIRE(report.readUint8() == ongoingOperations);
	std::map<uint16_t, uint8_t> statuses;
	for (uint8_t operation = 0; operation < ongoingOperations; operation++) {
		const uint16_t operationId = report.readUint16();
		statuses[operationId] = report.readUint8();
		CHECK(report.readUint8() == noProgress);
	}
	CHECK(statuses[pendingOperationId] == pendingStatus);
	CHECK(statuses[inProgressOperationId] == inProgressStatus);
	CHECK(statuses[onHoldOperationId] == static_cast<uint8_t>(State::ON_HOLD));
	CHECK(report.readPosition == report.dataSize);
}

TEST_CASE("Observe the file copy subservice 6.23.5.6", "[service][st23]") {
	using State = FileManagementService::FileCopyOperation::State;
	constexpr uint16_t firstOperationId = 600;
	constexpr uint16_t secondOperationId = 601;
	ServiceTests::reset();
	Message dummyMessage(FileManagementService::ServiceType, FileManagementService::MessageType::CopyFile, Message::TC, 0);
	CHECK_FALSE(Services.fileManagement.isFileCopyOperationInProgress());
	CHECK_FALSE(Services.fileManagement.isFileCopyOperationOnHold());
	CHECK_FALSE(Services.fileManagement.getPeriodicFileCopyReportingStatus());

	for (const uint16_t operationId: {firstOperationId, secondOperationId}) {
		REQUIRE(Services.fileManagement.addFileCopyOperation(operationId, "st23/source/file", "st23/dest/file",
		                                                     FileManagementService::FileCopyOperation::Type::COPY, dummyMessage)
		            .has_value());
	}
	CHECK_FALSE(Services.fileManagement.isFileCopyOperationInProgress());
	CHECK_FALSE(Services.fileManagement.isFileCopyOperationOnHold());

	Services.fileManagement.setOperationState(firstOperationId, State::IN_PROGRESS);
	CHECK(Services.fileManagement.isFileCopyOperationInProgress());
	CHECK_FALSE(Services.fileManagement.isFileCopyOperationOnHold());

	Services.fileManagement.setOperationState(secondOperationId, State::ON_HOLD);
	CHECK(Services.fileManagement.isFileCopyOperationInProgress());
	CHECK(Services.fileManagement.isFileCopyOperationOnHold());
}

TEST_CASE("Observe available unallocated memory 6.23.4.7", "[service][st23]") {
    uint32_t freeMemory = Services.fileManagement.getUnallocatedMemory();
    CHECK(freeMemory == 42);
}
