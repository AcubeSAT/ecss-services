#pragma once
#include <ECSS_Definitions.hpp>
#include <cstdint>
#include <etl/String.hpp>

using StepId = uint8_t;
using ParameterReportStructureId = uint8_t;
using EventDefinitionId = uint16_t;
using NumberOfEventActionDefinitions = uint8_t;
using ParameterId = uint16_t;
using PMONDefinitionId = uint16_t;
using ParameterSampleCount = uint16_t;
using SamplingInterval = uint16_t;
using MemoryAddress = uint32_t;
using MemoryId = uint8_t;
using ReadData = uint8_t;
using MemoryManagementChecksum = uint16_t;
using CRCSize = uint16_t;
/**
 * Length of the written, loaded or dumped data used in the Memory Management Service. It has the size of the length
 * field of an octet string (7.3.8d).
 */
using MemoryDataLength = uint16_t;
/**
 * Parameter Monitoring Identifier as used in the On-board Monitoring Service.
 */
using LargeMessageTransactionId = uint16_t;
using PartSequenceNum = uint16_t;
using PacketStoreSize = uint16_t;
using PacketStoreType = uint8_t;
/**
 * Virtual channel used in the Storage and Retrieval Service.
 */
using VirtualChannel = uint8_t;
using NumOfPacketStores = uint16_t;
using ApplicationProcessId = uint16_t;
/**
 * The types used for the numerical representation of service and message types.
 */
using ServiceTypeNum = uint8_t;
using MessageTypeNum = uint8_t;

/**
 * The type used for both the source and destination IDs of a TC or TM message respectively (see 5.4.2.1d/e)
 */
using ApplicationProcessUserId = uint16_t;
using SequenceCount = uint16_t;
/**
 * Filling percentages of the packet stores, either total or from the open retrieval start time tag.
 */
using PercentageFilled = uint16_t;
/**
 * The time interval at which the parameters are collected, expressed as units of the minimum sampling interval as per 6.3.3.2.c.5 #NOTE-2.
 */
using CollectionInterval = uint32_t;
using ErrorCode = uint16_t;
/**
 * The identifier of a file copy operation in the File Management Service.
 */
using FileCopyOperationId = uint16_t;
/**
 * The types used for the three Check Types and their variables in OnBoardMonitoringService.
 */
 using PMONRepetitionNumber = uint16_t;
 using PMONLimit = double;
 using PMONExpectedValue = uint64_t;
 using PMONBitMask = uint64_t;
 using NumberOfConsecutiveDeltaChecks = uint16_t;
 using DeltaThreshold = double;

using PacketStoreId = String<ECSSPacketStoreIdSize>;

/**
 * The starting byte position in a file for read/write operations, measured in bytes from the start of the file.
 */
using FileOffset = uint32_t;

/**
 * The number of bytes of a file area that starts at a @ref FileOffset, as TC[6,3], TC[6,7] and TM[6,8] give it
 */
using FileDataLength = FileOffset;

/**
 * Type of the number of instructions (N) in TC[6,1], TC[6,3] and TM[6,4]
 */
using InstructionType = uint16_t;
