#ifndef ECSS_SERVICES_MEMMANGSERVICE_HPP
#define ECSS_SERVICES_MEMMANGSERVICE_HPP

#include <etl/functional.h>
#include <etl/optional.h>
#include <etl/unordered_map.h>
#include <memory>
#include "ECSS_Definitions.hpp"
#include "ErrorHandler.hpp"
#include "Helpers/CRCHelper.hpp"
#include "Helpers/Filesystem.hpp"
#include "Helpers/Memory/Memory.hpp"
#include "Helpers/TypeDefinitions.hpp"
#include "Service.hpp"

/**
 * Number of Bits in Memory Management Checksum
 */
inline constexpr uint32_t BitsInMemoryManagementChecksum = 8 * sizeof(MemoryManagementChecksum);

/**
 * @ingroup Services
 */
class MemoryManagementService : public Service {
public:
	inline static constexpr ServiceTypeNum ServiceType = 6;

	enum MessageType : uint8_t {
		LoadObjectMemoryData = 1,
		LoadRawMemoryDataAreas = 2,
		DumpObjectMemoryData = 3,
		DumpedObjectMemoryDataReport = 4,
		DumpRawMemoryData = 5,
		DumpRawMemoryDataReport = 6,
		CheckObjectMemoryData = 7,
		CheckedObjectMemoryDataReport = 8,
		CheckRawMemoryData = 9,
		CheckRawMemoryDataReport = 10,
	};

	MemoryManagementService();

	/**
	 * Raw data memory management subservice class
	 *
	 * @details A class defining the raw data memory management subservice functions.
	 * 			As per the ECSS manual, each memory service has to have at most one raw memory
	 * 			data management subservice
	 */
	class RawDataMemoryManagement {
	private:
		MemoryManagementService& mainService; // NOLINT(cppcoreguidelines-avoid-const-or-ref-data-members) // Used to access main class's members

	public:
		explicit RawDataMemoryManagement(MemoryManagementService& parent);

		/**
		 * TC[6,5] read raw memory values
		 *
		 * @details This function reads the raw data from the RAM memory and
		 * 			triggers a TM[6,6] report
		 * @param request Provide the received message as a parameter
		 * @todo (#221) In later embedded version, implement error checking for address validity for
		 * 		 different memory types
		 * @todo (#222) Only allow aligned memory address to be start addresses
		 */
		void dumpRawData(Message& request);

		/**
		 * TC[6,9] check raw memory data
		 *
		 * @details This function reads the raw data from the specified memory and
		 * 			triggers a TM[6,10] report
		 * @param request Provide the received message as a parameter
		 * @todo (#221) In later embedded version, implement error checking for address validity for
		 * 		 different memory types
		 * @todo (#222) Only allow aligned memory address to be start addresses
		 */
		void checkRawData(Message& request);
	} rawDataMemorySubservice;

	/**
	 * Structured data memory management subservice class. This class offers the capability of handling structured data
	 * in a memory. For example, it can handle the transfer of a stored file from a Memory to the Ground Station.
	 * @attention This service is using octet strings for base - meaning that we append the length of the base string
	 * before the base section in the data array.
	 * @note In the "Base plus offset" scheme, as defined by 6.6.4.3, the base is the full path of a file of the file
	 * management service (see clause 6.23). The bases are dynamic, and their identifier type is the memory object
	 * identifier (6.6.4.3b, 6.6.4.3d).
	 * @note We assume that only one memory is managed by the current subservice. That means that we don't read the first byte(s) in any of the TC/TMs to get the memory ID.
	 * @note The subservice has write access to the memory (6.6.4.2c). A locked file is write protected.
	 * @note Loads and dumps carry no checksum (6.6.4.1a). The memory access alignment is 1 byte. A request can contain
	 * several instructions (8.6.1b).
	 * @note The subservice can check object memory data (6.6.4.6a). The checksums of TM[6,8] are the CRC16 that
	 * CRCHelper calculates.
	 * @note A file has no maximum size. A load can start at any offset up to the end of the file, and the file grows
	 * when the data goes past its end.
	 * @note A request without instructions is rejected (6.6.4.4b, 6.6.4.5b, 6.6.4.6b).
	 */
	class StructuredDataMemoryManagementSubService {
		MemoryManagementService& mainService;

	public:
		explicit StructuredDataMemoryManagementSubService(MemoryManagementService& parent)
			: mainService(parent) {
		}

		/**
		 * TC[6,1] load object memory data
		 *
		 * @details Writes the data of each instruction to the file, at the offset of the instruction. The request is
		 * rejected before anything is written if the file does not exist or is locked, or if an instruction starts
		 * past the end of the file (6.6.4.4e). A failed write stops the request with a failed completion of execution
		 * (6.6.4.4i).
		 * @param request The TC[6,1] request message
		 */
		static void loadObjectMemoryData(Message& request);

		/**
		 * TC[6,3] dump object memory data
		 *
		 * @details Reads the area of each instruction from the file and sends all of them in one TM[6,4] report. An
		 * instruction whose area goes past the end of the file is rejected and left out of the report (6.6.4.5f-j).
		 * The request is rejected if the file does not exist or if the report does not fit in one message (6.6.4.5c).
		 * A failed read stops the request with a failed completion of execution, and no report is sent.
		 * @param request The TC[6,3] request message
		 */
		void dumpObjectMemoryData(Message& request) const;

		/**
		 * TC[6,7] check object memory data
		 *
		 * @details Calculates the checksum of the area of each instruction and sends all of them in one TM[6,8]
		 * report. An instruction whose area goes past the end of the file is rejected and left out of the report
		 * (6.6.4.6f-j). The request is rejected if the file does not exist (6.6.4.6c) or if the report does not fit
		 * in one message. A failed read stops the request with a failed completion of execution, and no report is
		 * sent.
		 * @param request The TC[6,7] request message
		 */
		void checkObjectMemoryData(Message& request) const;

	private:
		/**
		 * The size of the offset and the data length that start each instruction of TC[6,1] and each notification of
		 * TM[6,4] (8.6.2.1, 8.6.2.4)
		 */
		static constexpr uint16_t DataHeaderSize = sizeof(FileOffset) + sizeof(MemoryDataLength);

		/**
		 * The size of the offset and the length of each instruction of TC[6,3] and TC[6,7] (8.6.2.3, 8.6.2.7)
		 */
		static constexpr uint16_t AreaInstructionSize = sizeof(FileOffset) + sizeof(FileDataLength);

		/**
		 * Checks all the instructions of a TC[6,1] request before any of them is executed (6.6.4.4e, 6.6.4.4g). An
		 * instruction can start at any offset up to the end of the file, including the data that the instructions
		 * before it load.
		 * @param request The TC[6,1] request, with its read position at the first instruction
		 * @param numberOfInstructions The number of instructions in the request
		 * @param objectSize The size of the file before the request
		 * @return True if every instruction is valid. Otherwise, it reports the error and returns false.
		 */
		static bool checkLoadInstructions(Message& request, InstructionType numberOfInstructions, size_t objectSize);

		/**
		 * Executes a TC[6,3] or TC[6,7] request, after its message type is checked. It sends one report with a
		 * notification for each area that lies inside the file (6.6.4.5, 6.6.4.6).
		 * @param request The TC[6,3] or TC[6,7] request message
		 * @param reportType DumpedObjectMemoryDataReport or CheckedObjectMemoryDataReport
		 */
		void reportObjectMemoryData(Message& request, MessageType reportType) const;

		/**
		 * Counts the instructions of a TC[6,3] or TC[6,7] request whose area lies inside the file. The failed starts of
		 * execution of the other instructions are reported only for a request that isn't rejected (6.6.4.5c,
		 * 6.6.4.5g, 6.6.4.6g).
		 * @param request The request, with its read position at the first instruction
		 * @param numberOfInstructions The number of instructions in the request
		 * @param fullPath The base of the request
		 * @param objectSize The size of the file
		 * @param reportType The type of the report that answers the request
		 * @return The number of valid instructions, or nothing if the report does not fit in one message (6.6.4.5c4)
		 * or the request is too short
		 */
		static etl::optional<InstructionType> countValidInstructions(Message& request, InstructionType numberOfInstructions,
		                                                             const Filesystem::Path& fullPath, size_t objectSize,
		                                                             MessageType reportType);

		/**
		 * Checks whether the area of @p length bytes that starts at @p offset lies inside a file of @p objectSize bytes
		 */
		static bool isInsideObject(FileOffset offset, FileDataLength length, size_t objectSize);

		/**
		 * Reads an area of a file and appends its offset and data to a TM[6,4] report
		 * @param report The TM[6,4] report, which already contains the base and N (8.6.2.4)
		 * @param fullPath The path of the file
		 * @param offset The offset of the area
		 * @param readLength The length of the area
		 * @return False if the file could not be read
		 */
		static bool appendDumpedStructuredData(Message& report, const Filesystem::Path& fullPath, FileOffset offset,
		                                       FileDataLength readLength);

		/**
		 * Calculates the checksum of an area of a file and appends its offset, length and checksum to a TM[6,8] report
		 * @param report The TM[6,8] report, which already contains the base and N (8.6.2.8)
		 * @param fullPath The path of the file
		 * @param offset The offset of the area
		 * @param length The length of the area
		 * @return False if the file could not be read
		 */
		static bool appendCheckedStructuredData(Message& report, const Filesystem::Path& fullPath, FileOffset offset,
		                                        FileDataLength length);
	};

	/**
	 * The instance of the structured data memory management subservice, used to access its functions.
	 */
	StructuredDataMemoryManagementSubService structuredDataMemoryManagementSubService;

	/**
	 * TC[6,2] load raw values to memory
	 *
	 * @details This function loads new values to memory data areas
	 * 			specified in the request
	 * @param request Provide the received message as a parameter
	 * @todo (#222) Only allow aligned memory address to be start addresses
	 */
	void loadRawData(Message& request);

	/**
	 * It is responsible to call the suitable function that executes a telecommand packet. The source of that packet
	 * is the ground station.
	 *
	 * @note This function is called from the main execute() that is defined in the file MessageParser.hpp
	 * @param message Contains the necessary parameters to call the suitable subservice
	 */
	void execute(Message& message);

private:
	/**
	 * Get Memory from ID
	 *
	 * @param memId The memory ID that corresponds to a memory instance
	 */
	etl::optional<etl::reference_wrapper<Memory>> getMemoryFromId(MemoryId memId) {
	if (memId < memoryVector.size()) {
		return memoryVector[memId];
	}
	return etl::nullopt;
	}

	/**
	 * Validate the data according to checksum calculation
	 */
	static bool dataValidator(const uint8_t* data, MemoryManagementChecksum checksum,
                                                   MemoryDataLength length) {
	return (checksum == CRCHelper::calculateCRC(data, length));
	}
	/**
	* Initialize vector that holds all memory instances
	*/
	void initializeMemoryVector();

	etl::vector<etl::reference_wrapper<Memory>, MaxValidMemoryIds> memoryVector;
};

#endif // ECSS_SERVICES_MEMMANGSERVICE_HPP
