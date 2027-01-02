#ifndef ECSS_SERVICES_MEMMANGSERVICE_HPP
#define ECSS_SERVICES_MEMMANGSERVICE_HPP

#include <etl/expected.h>
#include <etl/functional.h>
#include <etl/optional.h>
#include <etl/span.h>
#include <etl/vector.h>
#include "ECSS_Configuration.hpp"
#include "ECSS_Definitions.hpp"
#include "ErrorHandler.hpp"
#include "Helpers/CRCHelper.hpp"
#ifdef SERVICE_MEMORY_OBJECTS
#include "Helpers/Filesystem.hpp"
#endif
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

		/**
		 * Report the requested raw memory areas in TM[6,6] or their checksums in TM[6,10].
		 * @todo (#257) Report a failed start of execution for an unknown memory ID.
		 */
		void reportRawData(Message& request);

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
	} rawDataMemorySubservice{*this};

#ifdef SERVICE_MEMORY_OBJECTS
	/**
	 * Structured data memory management subservice (6.6.4).
	 *
	 * The base is the full path of a file in a single memory. The request omits the memory ID.
	 * Each offset counts bytes from the start of the file. Loads and dumps carry no checksum.
	 * TC[6,7] requests a CRC16 for each area.
	 */
	class StructuredDataMemoryManagement {
	private:
		MemoryManagementService& mainService;

		/**
		 * A TC[6,1] instruction refers to the data in the request until the write completes.
		 */
		struct LoadInstruction {
			FileOffset offset;
			etl::span<const uint8_t> data;
		};

		static constexpr size_t DataHeaderSize = sizeof(FileOffset) + sizeof(MemoryDataLength);
		static constexpr size_t AreaInstructionSize = sizeof(FileOffset) + sizeof(FileDataLength);

		/**
		 * Retrieves the attributes of the requested file or reports the failed start of execution.
		 */
		static etl::optional<Filesystem::Attributes> objectAttributes(const Message& request, const Filesystem::Path& path);

		/**
		 * Reads one TC[6,1] instruction. The data view is valid while the request is unchanged.
		 */
		static etl::optional<LoadInstruction> readLoadInstruction(Message& request);

		/**
		 * TC[6,1] Load object memory data (6.6.4.4).
		 * An offset beyond all earlier writes must be within the original file. Check this condition for the
		 * whole request before writing. An instruction may overwrite data appended by an earlier instruction.
		 */
		void loadObjectMemoryData(Message& request, const Filesystem::Path& path, InstructionType count) const;

		/**
		 * TC[6,3] Dump object memory data or TC[6,7] check object memory data (6.6.4.5 and 6.6.4.6).
		 * Append valid areas directly to the report. A size error takes precedence over individual area errors.
		 */
		void reportObjectMemoryData(Message& request, const Filesystem::Path& path, InstructionType count) const;

		/**
		 * Appends the offset and file data for one area of TM[6,4].
		 */
		static etl::expected<void, Filesystem::Error> appendDumpedArea(Message& report, const Filesystem::Path& path,
		                                                              FileOffset offset, FileDataLength length);

		/**
		 * Appends one area with its checksum to TM[6,8].
		 */
		static etl::expected<void, Filesystem::Error> appendCheckedArea(Message& report, const Filesystem::Path& path,
		                                                               FileOffset offset, FileDataLength length);

	public:
		explicit StructuredDataMemoryManagement(MemoryManagementService& parent);

		/**
		 * Hands an object request to the platform. A platform with a file task must queue a copy of the request
		 * and call execute() on that task. The host executes the request directly.
		 */
		void startRequest(Message& request) const;

		/**
		 * Executes an object request on the task that owns the file access.
		 */
		void execute(Message& request) const;
	} structuredDataMemorySubservice{*this};
#endif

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
