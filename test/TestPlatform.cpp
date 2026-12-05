#define CATCH_CONFIG_EXTERNAL_INTERFACES


#include <Logger.hpp>
#include <Message.hpp>
#include <Service.hpp>
#include <catch2/catch_all.hpp>
#include "Helpers/Demangle.hpp"
#include <filesystem>
#include <fstream>
#include "Helpers/Parameter.hpp"
#include "Helpers/TimeGetter.hpp"
#include "Parameters/PlatformParameters.hpp"
#include "Platform/x86/Helpers/TestFilesystem.hpp"
#include "Services/FunctionManagementService.hpp"
#include "Services/ParameterService.hpp"
#include "Services/ParameterStatisticsService.hpp"
#include "Services/ServiceTests.hpp"

UTCTimestamp TimeGetter::getCurrentTimeUTC() {
	return ServiceTests::getMockTime();
}

Time::DefaultCUC TimeGetter::getCurrentTimeDefaultCUC() {
	UTCTimestamp timeUTC = getCurrentTimeUTC();
	Time::DefaultCUC timeCUC(timeUTC);
	return timeCUC;
}

[[maybe_unused]] const int etlErrorLoggerRegistered = (ErrorHandler::registerEtlErrorLogger(), 0);

// Explicit template specializations for the logError() function
template void ErrorHandler::logError(const Message&, ErrorHandler::AcceptanceErrorType);
template void ErrorHandler::logError(const Message&, ErrorHandler::ExecutionStartErrorType);
template void ErrorHandler::logError(const Message&, ErrorHandler::ExecutionProgressErrorType);
template void ErrorHandler::logError(const Message&, ErrorHandler::ExecutionCompletionErrorType);
template void ErrorHandler::logError(const Message&, ErrorHandler::RoutingErrorType);
template void ErrorHandler::logError(ErrorHandler::InternalErrorType);

// Initialisation of ServiceTests properties
std::vector<Message> ServiceTests::queuedMessages = std::vector<Message>();
std::multimap<std::pair<ErrorHandler::ErrorSource, uint16_t>, bool> ServiceTests::thrownErrors =
    std::multimap<std::pair<ErrorHandler::ErrorSource, uint16_t>, bool>();
std::string ServiceTests::lastLog;
bool ServiceTests::expectingErrors = false;

void Service::platformSpecificHandleMessage(Message&) {}

template <typename ErrorType>
void ErrorHandler::logError(const Message&, ErrorType errorType) {
	logError(errorType);
}

template <typename ErrorType>
void ErrorHandler::logError(ErrorType errorType) {
	ServiceTests::addError(ErrorHandler::findErrorSource<ErrorType>(), errorType);

	auto errorCategory = Demangler::demangle<ErrorType>();
	auto errorNumber = std::underlying_type_t<ErrorType>(errorType);

	LOG_ERROR << "Error " << errorCategory << " with number " << errorNumber;
}

void Logger::log(Logger::LogLevel level, etl::istring& message) {
	// Logs while testing are passed on to Catch2, if they are important enough
	if (level >= Logger::warning) {
		ServiceTests::lastLog = message.c_str();
		UNSCOPED_INFO(message.c_str());
	}
}

template <>
void convertValueToString(String<LOGGER_MAX_MESSAGE_SIZE>& message, char* value) {
	message.append(value);
}

template <>
void convertValueToString(String<LOGGER_MAX_MESSAGE_SIZE>& message, const char* value) {
	message.append(value);
}

struct ServiceTestsListener : Catch::EventListenerBase {
	using EventListenerBase::EventListenerBase; // inherit constructor

	void testRunStarting(Catch::TestRunInfo const&) override {
		current_path(std::filesystem::temp_directory_path());
		ServiceTests::reset();
		Filesystem::initializeFileSystems();
	}

	void sectionEnded(Catch::SectionStats const&) override {
		// Make sure we don't have any errors
		if (not ServiceTests::isExpectingErrors()) {
			// An Error was thrown with this Message. If you expected this to happen, please call a
			// corresponding assertion function from ServiceTests to silence this message.
			UNSCOPED_INFO("Found " << ServiceTests::countErrors() << " errors at end of section: ");
			for (auto error: ServiceTests::getThrownErrors()) {
				UNSCOPED_INFO("  Error " << error.second << " (type " << error.first << ")");
			}
			CHECK(ServiceTests::hasNoErrors());
		}

		ServiceTests::resetErrors();
	}

	void testCaseEnded(Catch::TestCaseStats const&) override {
		// Tear-down after a test case is run
		ServiceTests::reset();
	}
};

/**
 * Extension of x86's specific \ref PlatformParameters namespace.
 * The parameters declared below are only used for testing purposes.
 */
namespace PlatformParameters {
	inline Parameter<uint32_t> parameter4(5);
	inline Parameter<uint8_t> parameter5(11);
	inline Parameter<uint32_t> parameter6(23);
	inline Parameter<uint32_t> parameter7(53);
	inline Parameter<uint8_t> parameter8(55);
	inline Parameter<uint16_t> parameter9(32);
	inline Parameter<uint32_t> parameter10(43);
	inline Parameter<uint32_t> parameter11(91);
	inline Parameter<uint8_t> parameter12(1);
	inline Parameter<uint8_t> parameter13(1);
	inline Parameter<uint8_t> parameter14(1);
	inline Parameter<uint8_t> parameter15(1);
	inline Parameter<uint8_t> parameter16(1);
	inline Parameter<uint8_t> parameter17(1);
	inline Parameter<uint8_t> parameter18(1);
	inline Parameter<uint8_t> parameter19(1);
	inline Parameter<uint8_t> parameter20(1);
	inline Parameter<uint8_t> parameter21(1);
	inline Parameter<uint8_t> parameter22(1);
	inline Parameter<uint8_t> parameter23(1);
	inline Parameter<uint8_t> parameter24(1);
	inline Parameter<uint8_t> parameter25(1);
	inline Parameter<uint8_t> parameter26(1);
	inline Parameter<uint8_t> parameter27(1);
	inline Parameter<uint8_t> parameter28(1);
	inline Parameter<uint8_t> parameter29(1);
	inline Parameter<uint8_t> parameter30(1);
	inline Parameter<uint8_t> parameter31(1);
	inline Parameter<uint8_t> parameter32(1);
	inline Parameter<uint8_t> parameter33(1);
	inline Parameter<uint8_t> parameter34(1);
	inline Parameter<uint16_t> parameter35(0);
	inline Parameter<uint8_t> parameter36(0);

} // namespace PlatformParameters

/**
 * Specific definition for \ref ParameterService's initialize function, for testing purposes.
 */

void ParameterService::initializeParameterMap() {
	parameters = {
	    {uint16_t{0}, PlatformParameters::parameter1},
	    {uint16_t{1}, PlatformParameters::parameter2},
	    {uint16_t{2}, PlatformParameters::parameter3},
	    {uint16_t{3}, PlatformParameters::parameter4},
	    {uint16_t{4}, PlatformParameters::parameter5},
	    {uint16_t{5}, PlatformParameters::parameter6},
	    {uint16_t{6}, PlatformParameters::parameter7},
	    {uint16_t{7}, PlatformParameters::parameter8},
	    {uint16_t{8}, PlatformParameters::parameter9},
	    {uint16_t{9}, PlatformParameters::parameter10},
	    {uint16_t{10}, PlatformParameters::parameter11},
	    {uint16_t{11}, PlatformParameters::parameter12},
	    {uint16_t{12}, PlatformParameters::parameter13},
	    {uint16_t{13}, PlatformParameters::parameter14},
	    {uint16_t{14}, PlatformParameters::parameter15},
	    {uint16_t{15}, PlatformParameters::parameter16},
	    {uint16_t{16}, PlatformParameters::parameter17},
	    {uint16_t{17}, PlatformParameters::parameter18},
	    {uint16_t{18}, PlatformParameters::parameter19},
	    {uint16_t{19}, PlatformParameters::parameter20},
	    {uint16_t{20}, PlatformParameters::parameter21},
	    {uint16_t{21}, PlatformParameters::parameter22},
	    {uint16_t{22}, PlatformParameters::parameter23},
	    {uint16_t{23}, PlatformParameters::parameter24},
	    {uint16_t{24}, PlatformParameters::parameter25},
	    {uint16_t{25}, PlatformParameters::parameter26},
	    {uint16_t{26}, PlatformParameters::parameter27},
	    {uint16_t{27}, PlatformParameters::parameter28},
	    {uint16_t{28}, PlatformParameters::parameter29},
	    {uint16_t{29}, PlatformParameters::parameter30},
	    {uint16_t{30}, PlatformParameters::parameter31},
	    {uint16_t{31}, PlatformParameters::parameter32},
	    {uint16_t{32}, PlatformParameters::parameter33},
	    {uint16_t{33}, PlatformParameters::parameter34},
	    {uint16_t{34}, PlatformParameters::parameter35},
	    {uint16_t{35}, PlatformParameters::parameter36},
	};
}

void TimeBasedSchedulingService::notifyNewActivityAddition() {}

void ParameterStatisticsService::initializeStatisticsMap() {
	statisticsMap = {};
}

etl::optional<Filesystem::FileCreationError> createFile(const Filesystem::Path& path) {
	return Filesystem::createFile(path);
}

etl::optional<Filesystem::FileDeletionError> deleteFile(const Filesystem::Path& path) {
	return Filesystem::deleteFile(path);
}

etl::optional<Filesystem::NodeType> getNodeType(const Filesystem::Path& path) {
	return Filesystem::getNodeType(path);
}

etl::expected<Filesystem::Attributes, Filesystem::FileAttributeError> getFileAttributes(const Filesystem::Path& path) {
	return Filesystem::getFileAttributes(path);
}

etl::expected<void, Filesystem::FilePermissionModificationError> lockFile(const Filesystem::Path& path) {
	return Filesystem::lockFile(path);
}

etl::expected<void, Filesystem::FilePermissionModificationError> unlockFile(const Filesystem::Path& path) {
	return Filesystem::unlockFile(path);
}


Filesystem::FileLockStatus getFileLockStatus(const Filesystem::Path& path) {
	return Filesystem::getFileLockStatus(path);
}

etl::optional<Filesystem::DirectoryCreationError> createDirectory(const Filesystem::Path& path) {
	return Filesystem::createDirectory(path);
}

etl::optional<Filesystem::DirectoryDeletionError> deleteDirectory(const Filesystem::Path& path) {
	return Filesystem::deleteDirectory(path);
}

uint32_t getUnallocatedMemory() {
	return Filesystem::getUnallocatedMemory();
}


void st08FunctionTest(String<ECSSFunctionMaxArgLength> a) {
	PlatformParameters::parameter35.setValue(static_cast<uint8_t>(a[0]) << 8 | static_cast<uint8_t>(a[1]));
	PlatformParameters::parameter36.setValue(static_cast<uint8_t>(a[2]));
}

void FunctionManagementService::initializeFunctionMap() {
	FunctionManagementService::include(String<ECSSFunctionNameLength>("st08FunctionTest"), &st08FunctionTest);
}

void StorageAndRetrievalService::initializeStorageAndRetrievalServiceStructures() {
}

void StorageAndRetrievalService::releaseRetrievedPacket(Message& packet, VirtualChannel virtualChannel) {
	ServiceTests::queue(packet, virtualChannel);
}

void PacketSelectionSubservice::initializePacketSelectionSubServiceStructures() {}

void RealTimeForwardingControlService::initializeRealTimeForwardingServiceStructures() {
	applicationProcessConfiguration.addAllReportsOfApplication(ApplicationId);
}

void Service::releaseMessage(Message& message) {
	ServiceTests::queue(message);
}

CATCH_REGISTER_LISTENER(ServiceTestsListener)
