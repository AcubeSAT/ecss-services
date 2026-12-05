#include <chrono>
#include <iostream>
#include "Helpers/TimeGetter.hpp"
#include "Message.hpp"
#include "ServiceTests.hpp"
#include "Services/StorageAndRetrievalService.hpp"
#include "catch2/catch_all.hpp"
#include "etl/span.h"

StorageAndRetrievalService& storageAndRetrieval = Services.storageAndRetrieval;

Time::DefaultCUC timestamps1[6] = {Time::DefaultCUC(2), Time::DefaultCUC(4), Time::DefaultCUC(5), Time::DefaultCUC(7), Time::DefaultCUC(9),
                                   Time::DefaultCUC(11)};
Time::DefaultCUC timestamps2[5] = {Time::DefaultCUC(0), Time::DefaultCUC(1), Time::DefaultCUC(4), Time::DefaultCUC(15), Time::DefaultCUC(22)};
Time::DefaultCUC timestamps3[4] = {Time::DefaultCUC(4), Time::DefaultCUC(7), Time::DefaultCUC(9), Time::DefaultCUC(14)};
Time::DefaultCUC timestamps4[8] = {Time::DefaultCUC(4), Time::DefaultCUC(6), Time::DefaultCUC(34), Time::DefaultCUC(40), Time::DefaultCUC(44),
                                   Time::DefaultCUC(51), Time::DefaultCUC(52), Time::DefaultCUC(58)};

void initializePacketStores() {
	NumOfPacketStores numOfPacketStores = 4;
	uint8_t concatenatedPacketStoreNames[] = "ps2ps25ps799ps5555";
	uint16_t offsets[5] = {0, 3, 7, 12, 18};
	PacketStoreSize sizes[4] = {100, 200, 550, 340};
	VirtualChannel virtualChannels[4] = {4, 6, 1, 2};

	for (int i = 0; i < numOfPacketStores; i++) {
		uint8_t packetStoreData[ECSSPacketStoreIdSize];
		std::fill(std::begin(packetStoreData), std::end(packetStoreData), 0);
		std::copy(concatenatedPacketStoreNames + offsets[i], concatenatedPacketStoreNames + offsets[i + 1],
		          packetStoreData);

		PacketStoreId packetStoreId(packetStoreData);
		PacketStore newPacketStore;
		newPacketStore.storageEnabled = true;
		newPacketStore.sizeInBytes = sizes[i];
		newPacketStore.packetStoreType = ((i % 2) == 0) ? PacketStore::Circular : PacketStore::Bounded;
		newPacketStore.virtualChannel = virtualChannels[i];
		storageAndRetrieval.addPacketStore(packetStoreId, newPacketStore);
	}
}

void validPacketStoreCreationRequest(Message& request) {
	NumOfPacketStores numOfPacketStores = 4;
	request.appendUint16(numOfPacketStores);
	uint8_t concatenatedPacketStoreNames[] = "ps2ps25ps799ps5555";
	uint16_t offsets[5] = {0, 3, 7, 12, 18};
	PacketStoreSize sizes[4] = {100, 200, 550, 340};
	VirtualChannel virtualChannels[4] = {4, 6, 1, 2};
	PacketStoreType packetStoreTypeCode[2] = {0, 1};

	for (int i = 0; i < numOfPacketStores; i++) {
		uint8_t packetStoreData[ECSSPacketStoreIdSize];
		std::fill(std::begin(packetStoreData), std::end(packetStoreData), 0);
		std::copy(concatenatedPacketStoreNames + offsets[i], concatenatedPacketStoreNames + offsets[i + 1],
		          packetStoreData);

		PacketStoreId packetStoreId(packetStoreData);
		request.appendString(packetStoreId);
		request.append<PacketStoreSize>(sizes[i]);
		if ((i % 2) == 0) {
			request.append<PacketStoreType>(packetStoreTypeCode[0]);
		} else {
			request.append<PacketStoreType>(packetStoreTypeCode[1]);
		}
		request.append<VirtualChannel>(virtualChannels[i]);
	}
}

void invalidPacketStoreCreationRequest(Message& request) {
	NumOfPacketStores numOfPacketStores = 5;
	request.appendUint16(numOfPacketStores);
	uint8_t concatenatedPacketStoreNames[] = "ps2ps1ps2ps44ps0000";
	uint16_t offsets[6] = {0, 3, 6, 9, 13, 19};
	PacketStoreSize sizes[5] = {33, 55, 66, 77, 99};
	VirtualChannel invalidChannel1 = VirtualChannelLimits.min - 1;
	VirtualChannel invalidChannel2 = VirtualChannelLimits.max + 1;
	VirtualChannel virtualChannels[5] = {5, invalidChannel1, 1, invalidChannel2, 2};
	PacketStoreType packetStoreTypeCode[2] = {0, 1};

	for (int i = 0; i < numOfPacketStores; i++) {
		uint8_t packetStoreData[ECSSPacketStoreIdSize];
		std::fill(std::begin(packetStoreData), std::end(packetStoreData), 0);
		std::copy(concatenatedPacketStoreNames + offsets[i], concatenatedPacketStoreNames + offsets[i + 1],
		          packetStoreData);

		PacketStoreId packetStoreId(packetStoreData);
		request.appendString(packetStoreId);
		request.append<PacketStoreSize>(sizes[i]);
		if ((i % 2) == 0) {
			request.append<PacketStoreType>(packetStoreTypeCode[0]);
		} else {
			request.append<PacketStoreType>(packetStoreTypeCode[1]);
		}
		request.append<VirtualChannel>(virtualChannels[i]);
	}
}

etl::array<PacketStoreId, 4> validPacketStoreIds() {
	uint8_t packetStoreData[ECSSPacketStoreIdSize] = "ps2";
	uint8_t packetStoreData2[ECSSPacketStoreIdSize] = "ps25";
	uint8_t packetStoreData3[ECSSPacketStoreIdSize] = "ps799";
	uint8_t packetStoreData4[ECSSPacketStoreIdSize] = "ps5555";

	PacketStoreId id(packetStoreData);
	PacketStoreId id2(packetStoreData2);
	PacketStoreId id3(packetStoreData3);
	PacketStoreId id4(packetStoreData4);

	etl::array<PacketStoreId, 4> validPacketStores = {id, id2, id3, id4};
	return validPacketStores;
}

etl::array<PacketStoreId, 4> invalidPacketStoreIds() {
	uint8_t packetStoreData[ECSSPacketStoreIdSize] = "ps1";
	uint8_t packetStoreData2[ECSSPacketStoreIdSize] = "ps36";
	uint8_t packetStoreData3[ECSSPacketStoreIdSize] = "ps999";
	uint8_t packetStoreData4[ECSSPacketStoreIdSize] = "ps1234";

	PacketStoreId id(packetStoreData);
	PacketStoreId id2(packetStoreData2);
	PacketStoreId id3(packetStoreData3);
	PacketStoreId id4(packetStoreData4);

	etl::array<PacketStoreId, 4> validPacketStores = {id, id2, id3, id4};
	return validPacketStores;
}

void padWithZeros(etl::array<PacketStoreId, 4>& packetStoreIds) {
	uint8_t offsets[] = {3, 4, 5, 6};
	int index = 0;
	// Padding every empty position with zeros, to avoid memory garbage collection, which leads to a faulty result.
	for (auto& packetStoreId: packetStoreIds) {
		uint8_t startingPosition = offsets[index++];
		for (uint8_t i = startingPosition; i < ECSSPacketStoreIdSize; i++) {
			packetStoreId[i] = 0;
		}
	}
}

/**
 * Adds a packet to a packet store for each time stamp. Each packet carries its time stamp, which identifies it once it
 * is released.
 */
void addTelemetryPackets(const PacketStoreId& packetStoreId, etl::span<const Time::DefaultCUC> timestamps) {
	auto& storedTelemetryPackets = storageAndRetrieval.getPacketStore(packetStoreId).storedTelemetryPackets;
	for (const auto& timestamp: timestamps) {
		Message packet;
		packet.append<Time::DefaultCUC>(timestamp);
		storedTelemetryPackets.emplace_back(timestamp, packet);
	}
}

void addTelemetryPacketsInPacketStores() {
	auto packetStoreIds = validPacketStoreIds();

	addTelemetryPackets(packetStoreIds[0], timestamps1);
	addTelemetryPackets(packetStoreIds[1], timestamps2);
	addTelemetryPackets(packetStoreIds[2], timestamps3);
	addTelemetryPackets(packetStoreIds[3], timestamps4);
}

/**
 * Checks that the messages released from firstMessage onwards are the packets of addTelemetryPackets with the given
 * time stamps, from startTime to endTime, retrieved on the virtual channel of their packet store. Returns the position
 * of the message after them.
 */
uint64_t checkReleasedPacketTimes(uint64_t firstMessage, const PacketStoreId& packetStoreId,
                                  etl::span<const Time::DefaultCUC> timestamps, const Time::DefaultCUC& startTime,
                                  const Time::DefaultCUC& endTime = Time::DefaultCUC::max()) {
	const VirtualChannel VirtualChannelOfPacketStore = storageAndRetrieval.getPacketStore(packetStoreId).virtualChannel;
	uint64_t releasedMessage = firstMessage;
	for (const auto& timestamp: timestamps) {
		if (timestamp >= startTime and timestamp <= endTime) {
			REQUIRE(releasedMessage < ServiceTests::count());
			CHECK(ServiceTests::getVirtualChannel(releasedMessage) == VirtualChannelOfPacketStore);
			Message packet = ServiceTests::get(releasedMessage++);
			CHECK(packet.read<Time::DefaultCUC>() == timestamp);
		}
	}
	return releasedMessage;
}

void selectReportInPacketStore(const Message& report, const PacketStoreId& packetStoreId) {
	storageAndRetrieval.packetSelection.packetStoreAppProcessConfig[packetStoreId]
	    .definitions[std::make_pair(report.applicationId, report.serviceType)]
	    .push_back(report.messageType);
}

void resetPacketStores() {
	storageAndRetrieval.resetPacketStores();
}

/**
 * Stores copies of a telemetry packet at the same time stamp. Each copy carries its number, counting from
 * firstPacket, which identifies it once it is released.
 */
void storeTelemetryPackets(const Message& telemetry, const Time::DefaultCUC& timestamp, uint16_t numberOfPackets,
                           uint16_t firstPacket = 0) {
	for (uint16_t packetNumber = firstPacket; packetNumber < firstPacket + numberOfPackets; packetNumber++) {
		Message packet = telemetry;
		packet.appendUint16(packetNumber);
		storageAndRetrieval.storeTelemetry(packet, timestamp);
	}
}

/**
 * Checks that the messages released from firstMessage onwards are the packets of storeTelemetryPackets numbered
 * from firstPacket onwards, retrieved on the virtual channel of their packet store. Returns the position of the message
 * after them.
 */
uint64_t checkReleasedPackets(uint64_t firstMessage, const PacketStoreId& packetStoreId, uint16_t firstPacket,
                              uint16_t numberOfPackets) {
	const VirtualChannel VirtualChannelOfPacketStore = storageAndRetrieval.getPacketStore(packetStoreId).virtualChannel;
	REQUIRE(ServiceTests::count() == firstMessage + numberOfPackets);
	for (uint16_t i = 0; i < numberOfPackets; i++) {
		CHECK(ServiceTests::getVirtualChannel(firstMessage + i) == VirtualChannelOfPacketStore);
		Message packet = ServiceTests::get(firstMessage + i);
		CHECK(packet.readUint16() == firstPacket + i);
	}
	return firstMessage + numberOfPackets;
}

void executeForPacketStore(StorageAndRetrievalService::MessageType messageType, const PacketStoreId& packetStoreId) {
	constexpr NumOfPacketStores SinglePacketStore = 1;
	Message request(StorageAndRetrievalService::ServiceType, messageType, Message::TC, ApplicationId);
	request.appendUint16(SinglePacketStore);
	request.appendString(packetStoreId);
	MessageParser::execute(request);
}

constexpr auto RetrievalTimeLeft = std::chrono::seconds(60);

/**
 * Sets the by-time-range retrieval status of a packet store directly. An enabled retrieval ends RetrievalTimeLeft after
 * the current time, and stays enabled through the next request or stored message.
 */
void setByTimeRangeRetrievalStatus(PacketStore& packetStore, bool enabled) {
	packetStore.byTimeRangeRetrievalStatusEnabled = enabled;
	if (enabled) {
		packetStore.retrievalEndTime = TimeGetter::getCurrentTimeDefaultCUC() + RetrievalTimeLeft;
	}
}

/**
 * Checks that the by-time-range retrieval status of a packet store is disabled and its time window is cleared.
 */
void checkByTimeRangeRetrievalDisabled(const PacketStoreId& packetStoreId) {
	const auto& packetStore = storageAndRetrieval.getPacketStore(packetStoreId);
	REQUIRE(packetStore.byTimeRangeRetrievalStatusEnabled == false);
	REQUIRE(packetStore.retrievalStartTime == Time::DefaultCUC());
	REQUIRE(packetStore.retrievalEndTime == Time::DefaultCUC());
}

void executeForPacketStore(StorageAndRetrievalService::MessageType messageType, const Time::DefaultCUC& timeTag,
                           const PacketStoreId& packetStoreId) {
	constexpr NumOfPacketStores SinglePacketStore = 1;
	Message request(StorageAndRetrievalService::ServiceType, messageType, Message::TC, ApplicationId);
	request.append<Time::DefaultCUC>(timeTag);
	request.appendUint16(SinglePacketStore);
	request.appendString(packetStoreId);
	MessageParser::execute(request);
}

/**
 * Executes a TC[15,9] that starts the by-time-range retrieval of one packet store.
 */
void startByTimeRangeRetrieval(const PacketStoreId& packetStoreId, const Time::DefaultCUC& retrievalStartTime,
                               const Time::DefaultCUC& retrievalEndTime) {
	constexpr NumOfPacketStores SinglePacketStore = 1;
	Message request(StorageAndRetrievalService::ServiceType,
	                StorageAndRetrievalService::MessageType::StartByTimeRangeRetrieval, Message::TC, ApplicationId);
	request.appendUint16(SinglePacketStore);
	request.appendString(packetStoreId);
	request.append<Time::DefaultCUC>(retrievalStartTime);
	request.append<Time::DefaultCUC>(retrievalEndTime);
	MessageParser::execute(request);
}

TEST_CASE("Creating packet stores") {
	SECTION("Valid packet store creation request") {
		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::CreatePacketStores, Message::TC, 1);
		validPacketStoreCreationRequest(request);
		REQUIRE(storageAndRetrieval.currentNumberOfPacketStores() == 0);

		MessageParser::execute(request);

		CHECK(ServiceTests::count() == 0);
		REQUIRE(storageAndRetrieval.currentNumberOfPacketStores() == 4);

		auto packetStoreIds = validPacketStoreIds();
		padWithZeros(packetStoreIds);

		CHECK(storageAndRetrieval.getPacketStore(packetStoreIds[0]).sizeInBytes == 100);
		CHECK(storageAndRetrieval.getPacketStore(packetStoreIds[1]).sizeInBytes == 200);
		CHECK(storageAndRetrieval.getPacketStore(packetStoreIds[2]).sizeInBytes == 550);
		CHECK(storageAndRetrieval.getPacketStore(packetStoreIds[3]).sizeInBytes == 340);

		CHECK(storageAndRetrieval.getPacketStore(packetStoreIds[0]).virtualChannel == 4);
		CHECK(storageAndRetrieval.getPacketStore(packetStoreIds[1]).virtualChannel == 6);
		CHECK(storageAndRetrieval.getPacketStore(packetStoreIds[2]).virtualChannel == 1);
		CHECK(storageAndRetrieval.getPacketStore(packetStoreIds[3]).virtualChannel == 2);

		CHECK(storageAndRetrieval.getPacketStore(packetStoreIds[0]).packetStoreType ==
		      PacketStore::PacketStoreType::Circular);
		CHECK(storageAndRetrieval.getPacketStore(packetStoreIds[1]).packetStoreType ==
		      PacketStore::PacketStoreType::Bounded);
		CHECK(storageAndRetrieval.getPacketStore(packetStoreIds[2]).packetStoreType ==
		      PacketStore::PacketStoreType::Circular);
		CHECK(storageAndRetrieval.getPacketStore(packetStoreIds[3]).packetStoreType ==
		      PacketStore::PacketStoreType::Bounded);

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("Invalid packet store creation request") {
		uint8_t packetStoreData[ECSSPacketStoreIdSize] = "ps2";
		PacketStoreId existingPacketStoreId(packetStoreData);
		PacketStore existingPacketStore;
		storageAndRetrieval.addPacketStore(existingPacketStoreId, existingPacketStore);
		REQUIRE(storageAndRetrieval.currentNumberOfPacketStores() == 1);

		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::CreatePacketStores, Message::TC, 1);
		invalidPacketStoreCreationRequest(request);

		MessageParser::execute(request);

		CHECK(ServiceTests::count() == 4);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::InvalidVirtualChannel) == 2);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::AlreadyExistingPacketStore) == 2);
		REQUIRE(storageAndRetrieval.currentNumberOfPacketStores() == 2);

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("Exceeding the maximum number of packet stores") {
		initializePacketStores();
		REQUIRE(storageAndRetrieval.currentNumberOfPacketStores() == 4);

		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::CreatePacketStores, Message::TC, 1);
		invalidPacketStoreCreationRequest(request);

		MessageParser::execute(request);

		CHECK(ServiceTests::count() == 1);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::MaxNumberOfPacketStoresReached) == 1);

		ServiceTests::reset();
		Services.reset();
	}
}

TEST_CASE("Adding packet stores and telemetry past capacity") {
	constexpr int expectedErrors = 1;

	SECTION("Adding a packet store to a full map") {
		initializePacketStores();
		const auto newPacketStoreId = invalidPacketStoreIds().front();
		storageAndRetrieval.addPacketStore(newPacketStoreId, PacketStore());

		CHECK(ServiceTests::countThrownErrors(ErrorHandler::InternalErrorType::MapFull) == expectedErrors);
		CHECK(storageAndRetrieval.currentNumberOfPacketStores() == ECSSMaxPacketStores);
		CHECK_FALSE(storageAndRetrieval.packetStoreExists(newPacketStoreId));

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("Adding telemetry to full circular and bounded packet stores") {
		constexpr size_t circularStoreIndex = 0;
		constexpr size_t boundedStoreIndex = 1;
		constexpr uint64_t firstPacketTime = 0;
		constexpr uint64_t extraPackets = 2;
		constexpr uint64_t packetCount = ECSSMaxPacketStoreSize + extraPackets;
		constexpr uint64_t lastPacketTime = firstPacketTime + packetCount - 1;
		constexpr uint64_t lastBoundedPacketTime = firstPacketTime + ECSSMaxPacketStoreSize - 1;
		initializePacketStores();
		const auto packetStoreIds = validPacketStoreIds();
		const Message Telemetry(StorageAndRetrievalService::ServiceType,
		                        StorageAndRetrievalService::MessageType::PacketStoreConfigurationReport, Message::TM, ApplicationId);
		selectReportInPacketStore(Telemetry, packetStoreIds[circularStoreIndex]);
		selectReportInPacketStore(Telemetry, packetStoreIds[boundedStoreIndex]);
		for (uint64_t packetTime = firstPacketTime; packetTime <= lastPacketTime; packetTime++) {
			storageAndRetrieval.storeTelemetry(Telemetry, Time::DefaultCUC(packetTime));
		}

		auto& circularPackets = storageAndRetrieval.getPacketStore(packetStoreIds[circularStoreIndex]).storedTelemetryPackets;
		CHECK(circularPackets.size() == ECSSMaxPacketStoreSize);
		CHECK(circularPackets.front().first == Time::DefaultCUC(firstPacketTime + extraPackets));
		CHECK(circularPackets.back().first == Time::DefaultCUC(lastPacketTime));

		auto& boundedPackets = storageAndRetrieval.getPacketStore(packetStoreIds[boundedStoreIndex]).storedTelemetryPackets;
		CHECK(boundedPackets.size() == ECSSMaxPacketStoreSize);
		CHECK(boundedPackets.back().first == Time::DefaultCUC(lastBoundedPacketTime));
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::InternalErrorType::PacketStoreFull) == expectedErrors);

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("Reporting the first packet a full bounded packet store discards") {
		constexpr size_t BoundedStoreIndex = 1;
		constexpr uint64_t PacketTime = 0;
		constexpr NumOfPacketStores DeletedStores = 1;
		constexpr int ReportsAfterFirstDiscard = 1;
		constexpr int ReportsAfterStoringAgain = 2;
		constexpr int ReportsAfterDeletingContent = 3;
		initializePacketStores();
		const auto PacketStoreIds = validPacketStoreIds();
		const Time::DefaultCUC StorageTime(PacketTime);
		const Message Telemetry(StorageAndRetrievalService::ServiceType,
		                        StorageAndRetrievalService::MessageType::PacketStoreConfigurationReport, Message::TM, ApplicationId);
		selectReportInPacketStore(Telemetry, PacketStoreIds[BoundedStoreIndex]);
		auto& boundedStore = storageAndRetrieval.getPacketStore(PacketStoreIds[BoundedStoreIndex]);
		auto& boundedPackets = boundedStore.storedTelemetryPackets;

		while (not boundedPackets.full()) {
			storageAndRetrieval.storeTelemetry(Telemetry, StorageTime);
		}
		CHECK(ServiceTests::hasNoErrors());

		storageAndRetrieval.storeTelemetry(Telemetry, StorageTime);
		storageAndRetrieval.storeTelemetry(Telemetry, StorageTime);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::InternalErrorType::PacketStoreFull) == ReportsAfterFirstDiscard);

		boundedPackets.pop_front();
		storageAndRetrieval.storeTelemetry(Telemetry, StorageTime);
		storageAndRetrieval.storeTelemetry(Telemetry, StorageTime);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::InternalErrorType::PacketStoreFull) == ReportsAfterStoringAgain);

		Message deleteContent(StorageAndRetrievalService::ServiceType,
		                      StorageAndRetrievalService::MessageType::DeletePacketStoreContent, Message::TC, ApplicationId);
		deleteContent.append<Time::DefaultCUC>(StorageTime);
		deleteContent.appendUint16(DeletedStores);
		deleteContent.appendString(PacketStoreIds[BoundedStoreIndex]);
		boundedStore.openRetrievalStatus = PacketStore::Suspended;
		boundedStore.byTimeRangeRetrievalStatusEnabled = false;
		MessageParser::execute(deleteContent);
		REQUIRE(boundedPackets.empty());

		while (not boundedPackets.full()) {
			boundedPackets.push_back({StorageTime, Telemetry});
		}
		storageAndRetrieval.storeTelemetry(Telemetry, StorageTime);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::InternalErrorType::PacketStoreFull) == ReportsAfterDeletingContent);

		ServiceTests::reset();
		Services.reset();
	}
}

TEST_CASE("Storing telemetry in the packet stores that select it") {
	constexpr size_t FirstStoreIndex = 0;
	constexpr size_t SecondStoreIndex = 1;
	constexpr size_t UnselectedStoreIndex = 2;
	constexpr uint64_t PacketTime = 1;
	constexpr size_t StoredPackets = 1;
	initializePacketStores();
	const auto PacketStoreIds = validPacketStoreIds();
	const Message Report(StorageAndRetrievalService::ServiceType,
	                     StorageAndRetrievalService::MessageType::PacketStoreConfigurationReport, Message::TM, ApplicationId);
	auto& firstStore = storageAndRetrieval.getPacketStore(PacketStoreIds[FirstStoreIndex]);
	selectReportInPacketStore(Report, PacketStoreIds[FirstStoreIndex]);

	SECTION("Every enabled packet store that selects the report stores it") {
		selectReportInPacketStore(Report, PacketStoreIds[SecondStoreIndex]);
		storageAndRetrieval.storeTelemetry(Report, Time::DefaultCUC(PacketTime));

		REQUIRE(firstStore.storedTelemetryPackets.size() == StoredPackets);
		CHECK(firstStore.storedTelemetryPackets.front().first == Time::DefaultCUC(PacketTime));
		CHECK(firstStore.storedTelemetryPackets.front().second.messageType == Report.messageType);
		CHECK(storageAndRetrieval.getPacketStore(PacketStoreIds[SecondStoreIndex]).storedTelemetryPackets.size() == StoredPackets);
		CHECK(storageAndRetrieval.getPacketStore(PacketStoreIds[UnselectedStoreIndex]).storedTelemetryPackets.empty());

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("A disabled packet store doesn't store the report") {
		firstStore.storageEnabled = false;
		storageAndRetrieval.storeTelemetry(Report, Time::DefaultCUC(PacketTime));

		CHECK(firstStore.storedTelemetryPackets.empty());

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("A packet store doesn't store a report that its configuration doesn't select") {
		const Message OtherReport(StorageAndRetrievalService::ServiceType,
		                          StorageAndRetrievalService::MessageType::PacketStoresStatusReport, Message::TM, ApplicationId);
		storageAndRetrieval.storeTelemetry(OtherReport, Time::DefaultCUC(PacketTime));

		CHECK(firstStore.storedTelemetryPackets.empty());

		ServiceTests::reset();
		Services.reset();
	}
}

TEST_CASE("Deleting packet stores") {
	SECTION("Valid deletion of specified packet stores") {
		initializePacketStores();
		REQUIRE(storageAndRetrieval.currentNumberOfPacketStores() == 4);
		auto packetStoreIds = validPacketStoreIds();
		padWithZeros(packetStoreIds);

		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::DeletePacketStores, Message::TC, 1);
		NumOfPacketStores numOfPacketStores = 4;
		request.appendUint16(numOfPacketStores);

		for (auto& packetStoreId: packetStoreIds) {
			auto& packetStore = storageAndRetrieval.getPacketStore(packetStoreId);
			packetStore.storageEnabled = false;
			packetStore.byTimeRangeRetrievalStatusEnabled = false;
			packetStore.openRetrievalStatus = PacketStore::Suspended;
			request.appendString(packetStoreId);
		}

		MessageParser::execute(request);

		CHECK(ServiceTests::count() == 0);
		REQUIRE(storageAndRetrieval.currentNumberOfPacketStores() == 0);

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("Valid deletion of all packet stores") {
		initializePacketStores();
		REQUIRE(storageAndRetrieval.currentNumberOfPacketStores() == 4);
		auto packetStoreIds = validPacketStoreIds();
		padWithZeros(packetStoreIds);

		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::DeletePacketStores, Message::TC, 1);
		NumOfPacketStores numOfPacketStores = 0;
		request.appendUint16(numOfPacketStores);

		for (auto& packetStoreId: packetStoreIds) {
			auto& packetStore = storageAndRetrieval.getPacketStore(packetStoreId);
			packetStore.storageEnabled = false;
			packetStore.byTimeRangeRetrievalStatusEnabled = false;
			packetStore.openRetrievalStatus = PacketStore::Suspended;
		}

		MessageParser::execute(request);

		CHECK(ServiceTests::count() == 0);
		REQUIRE(storageAndRetrieval.currentNumberOfPacketStores() == 0);

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("Invalid deletion of specified packet stores") {
		initializePacketStores();
		REQUIRE(storageAndRetrieval.currentNumberOfPacketStores() == 4);
		auto packetStoreIds = validPacketStoreIds();
		padWithZeros(packetStoreIds);

		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::DeletePacketStores, Message::TC, 1);
		NumOfPacketStores numOfPacketStores = 4;
		request.appendUint16(numOfPacketStores);

		for (auto& packetStoreId: packetStoreIds) {
			auto& packetStore = storageAndRetrieval.getPacketStore(packetStoreId);
			packetStore.storageEnabled = false;
			packetStore.byTimeRangeRetrievalStatusEnabled = false;
			packetStore.openRetrievalStatus = PacketStore::Suspended;
			request.appendString(packetStoreId);
		}

		storageAndRetrieval.getPacketStore(packetStoreIds[0]).storageEnabled = true;
		setByTimeRangeRetrievalStatus(storageAndRetrieval.getPacketStore(packetStoreIds[1]), true);
		storageAndRetrieval.getPacketStore(packetStoreIds[2]).openRetrievalStatus = PacketStore::InProgress;
		storageAndRetrieval.getPacketStore(packetStoreIds[3]).storageEnabled = true;

		MessageParser::execute(request);

		CHECK(ServiceTests::count() == 4);
		REQUIRE(storageAndRetrieval.currentNumberOfPacketStores() == 4);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::DeletionOfPacketStoreWithStorageStatusEnabled) == 2);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::DeletionOfPacketWithByTimeRangeRetrieval) == 1);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::DeletionOfPacketWithOpenRetrievalInProgress) == 1);

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("Invalid deletion request of non existing packet stores") {
		initializePacketStores();
		REQUIRE(storageAndRetrieval.currentNumberOfPacketStores() == 4);
		auto packetStoreIds = invalidPacketStoreIds();

		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::DeletePacketStores, Message::TC, 1);
		NumOfPacketStores numOfPacketStores = 4;
		request.appendUint16(numOfPacketStores);

		for (auto& packetStoreId: packetStoreIds) {
			REQUIRE(not storageAndRetrieval.packetStoreExists(packetStoreId));
			request.appendString(packetStoreId);
		}

		MessageParser::execute(request);

		CHECK(ServiceTests::count() == 4);
		REQUIRE(storageAndRetrieval.currentNumberOfPacketStores() == 4);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::NonExistingPacketStore) == 4);

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("Deletion of all packet stores keeps the packet stores in use") {
		initializePacketStores();
		REQUIRE(storageAndRetrieval.currentNumberOfPacketStores() == 4);
		auto packetStoreIds = validPacketStoreIds();
		padWithZeros(packetStoreIds);

		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::DeletePacketStores, Message::TC, 1);
		NumOfPacketStores numOfPacketStores = 0;
		request.appendUint16(numOfPacketStores);

		for (auto& packetStoreId: packetStoreIds) {
			auto& packetStore = storageAndRetrieval.getPacketStore(packetStoreId);
			packetStore.storageEnabled = false;
			packetStore.byTimeRangeRetrievalStatusEnabled = false;
			packetStore.openRetrievalStatus = PacketStore::Suspended;
		}

		storageAndRetrieval.getPacketStore(packetStoreIds[0]).storageEnabled = true;
		setByTimeRangeRetrievalStatus(storageAndRetrieval.getPacketStore(packetStoreIds[1]), true);
		storageAndRetrieval.getPacketStore(packetStoreIds[2]).openRetrievalStatus = PacketStore::InProgress;
		storageAndRetrieval.getPacketStore(packetStoreIds[3]).openRetrievalStatus = PacketStore::InProgress;

		MessageParser::execute(request);

		// Requirement 6.15.3.8.2h: the instruction for all packet stores keeps these without a failure report
		CHECK(ServiceTests::hasNoErrors());
		CHECK(ServiceTests::count() == 0);
		REQUIRE(storageAndRetrieval.currentNumberOfPacketStores() == 4);

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("Both valid and invalid deletion requests") {
		initializePacketStores();
		REQUIRE(storageAndRetrieval.currentNumberOfPacketStores() == 4);
		auto correctPacketStoreIds = validPacketStoreIds();
		auto wrongPacketStoreIds = invalidPacketStoreIds();
		padWithZeros(correctPacketStoreIds);

		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::DeletePacketStores, Message::TC, 1);
		NumOfPacketStores numOfPacketStores = 8;
		request.appendUint16(numOfPacketStores);

		for (auto& packetStoreId: correctPacketStoreIds) {
			auto& packetStore = storageAndRetrieval.getPacketStore(packetStoreId);
			packetStore.storageEnabled = false;
			packetStore.byTimeRangeRetrievalStatusEnabled = false;
			packetStore.openRetrievalStatus = PacketStore::Suspended;
			request.appendString(packetStoreId);
		}

		for (auto& packetStoreId: wrongPacketStoreIds) {
			REQUIRE(not storageAndRetrieval.packetStoreExists(packetStoreId));
			request.appendString(packetStoreId);
		}

		storageAndRetrieval.getPacketStore(correctPacketStoreIds[0]).storageEnabled = true;
		setByTimeRangeRetrievalStatus(storageAndRetrieval.getPacketStore(correctPacketStoreIds[1]), true);

		MessageParser::execute(request);

		CHECK(ServiceTests::count() == 6);
		REQUIRE(storageAndRetrieval.currentNumberOfPacketStores() == 2);
		REQUIRE(storageAndRetrieval.packetStoreExists(correctPacketStoreIds[0]));
		REQUIRE(storageAndRetrieval.packetStoreExists(correctPacketStoreIds[1]));
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::DeletionOfPacketStoreWithStorageStatusEnabled) == 1);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::DeletionOfPacketWithByTimeRangeRetrieval) == 1);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::NonExistingPacketStore) == 4);

		ServiceTests::reset();
		Services.reset();
	}
}

TEST_CASE("Enabling the storage of packet stores") {
	SECTION("Valid enabling of storage") {
		initializePacketStores();
		REQUIRE(storageAndRetrieval.currentNumberOfPacketStores() == 4);
		auto packetStoreIds = validPacketStoreIds();
		padWithZeros(packetStoreIds);

		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::EnableStorageInPacketStores, Message::TC, 1);

		NumOfPacketStores numOfPacketStores = 2;
		request.appendUint16(numOfPacketStores);
		for (int i = 0; i < numOfPacketStores; i++) {
			REQUIRE(storageAndRetrieval.packetStoreExists(packetStoreIds[i]));
			storageAndRetrieval.getPacketStore(packetStoreIds[i]).storageEnabled = false;
			request.appendString(packetStoreIds[i]);
		}
		storageAndRetrieval.getPacketStore(packetStoreIds[2]).storageEnabled = false;
		storageAndRetrieval.getPacketStore(packetStoreIds[3]).storageEnabled = false;

		MessageParser::execute(request);

		CHECK(ServiceTests::count() == 0);
		REQUIRE(storageAndRetrieval.getPacketStore(packetStoreIds[0]).storageEnabled == true);
		REQUIRE(storageAndRetrieval.getPacketStore(packetStoreIds[1]).storageEnabled == true);
		REQUIRE(storageAndRetrieval.getPacketStore(packetStoreIds[2]).storageEnabled == false);
		REQUIRE(storageAndRetrieval.getPacketStore(packetStoreIds[3]).storageEnabled == false);

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("Invalid enabling of storage") {
		initializePacketStores();
		REQUIRE(storageAndRetrieval.currentNumberOfPacketStores() == 4);
		auto packetStoreIds = invalidPacketStoreIds();
		padWithZeros(packetStoreIds);

		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::EnableStorageInPacketStores, Message::TC, 1);

		NumOfPacketStores numOfPacketStores = 3;
		request.appendUint16(numOfPacketStores);
		for (int i = 0; i < numOfPacketStores; i++) {
			REQUIRE(not storageAndRetrieval.packetStoreExists(packetStoreIds[i]));
			request.appendString(packetStoreIds[i]);
		}

		MessageParser::execute(request);

		CHECK(ServiceTests::count() == 3);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::NonExistingPacketStore) == 3);

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("Enabling the storage of all packet stores") {
		initializePacketStores();
		auto packetStoreIds = validPacketStoreIds();
		padWithZeros(packetStoreIds);
		for (auto& packetStoreId: packetStoreIds) {
			storageAndRetrieval.getPacketStore(packetStoreId).storageEnabled = false;
		}

		REQUIRE(storageAndRetrieval.currentNumberOfPacketStores() == 4);

		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::EnableStorageInPacketStores, Message::TC, 1);

		NumOfPacketStores numOfPacketStores = 0;
		request.appendUint16(numOfPacketStores);

		MessageParser::execute(request);

		CHECK(ServiceTests::count() == 0);
		for (auto& packetStoreId: packetStoreIds) {
			REQUIRE(storageAndRetrieval.getPacketStore(packetStoreId).storageEnabled == true);
		}

		ServiceTests::reset();
		Services.reset();
	}
}

TEST_CASE("Disabling the storage of packet stores") {
	SECTION("Valid disabling of storage") {
		initializePacketStores();
		REQUIRE(storageAndRetrieval.currentNumberOfPacketStores() == 4);
		auto packetStoreIds = validPacketStoreIds();
		padWithZeros(packetStoreIds);

		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::DisableStorageInPacketStores, Message::TC, 1);

		NumOfPacketStores numOfPacketStores = 2;
		request.appendUint16(numOfPacketStores);
		for (int i = 0; i < numOfPacketStores; i++) {
			storageAndRetrieval.getPacketStore(packetStoreIds[i]).storageEnabled = true;
			request.appendString(packetStoreIds[i]);
		}
		storageAndRetrieval.getPacketStore(packetStoreIds[2]).storageEnabled = true;
		storageAndRetrieval.getPacketStore(packetStoreIds[3]).storageEnabled = true;

		MessageParser::execute(request);

		CHECK(ServiceTests::count() == 0);
		REQUIRE(storageAndRetrieval.getPacketStore(packetStoreIds[0]).storageEnabled == false);
		REQUIRE(storageAndRetrieval.getPacketStore(packetStoreIds[1]).storageEnabled == false);
		REQUIRE(storageAndRetrieval.getPacketStore(packetStoreIds[2]).storageEnabled == true);
		REQUIRE(storageAndRetrieval.getPacketStore(packetStoreIds[3]).storageEnabled == true);

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("Invalid disabling of storage") {
		initializePacketStores();
		REQUIRE(storageAndRetrieval.currentNumberOfPacketStores() == 4);
		auto packetStoreIds = invalidPacketStoreIds();
		padWithZeros(packetStoreIds);

		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::DisableStorageInPacketStores, Message::TC, 1);

		NumOfPacketStores numOfPacketStores = 3;
		request.appendUint16(numOfPacketStores);
		for (int i = 0; i < numOfPacketStores; i++) {
			REQUIRE(not storageAndRetrieval.packetStoreExists(packetStoreIds[i]));
			request.appendString(packetStoreIds[i]);
		}

		MessageParser::execute(request);

		CHECK(ServiceTests::count() == 3);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::NonExistingPacketStore) == 3);

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("Enabling the storage of all packet stores") {
		initializePacketStores();
		auto packetStoreIds = validPacketStoreIds();
		padWithZeros(packetStoreIds);
		REQUIRE(storageAndRetrieval.currentNumberOfPacketStores() == 4);

		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::DisableStorageInPacketStores, Message::TC, 1);

		NumOfPacketStores numOfPacketStores = 0;
		request.appendUint16(numOfPacketStores);

		MessageParser::execute(request);

		CHECK(ServiceTests::count() == 0);
		for (auto& packetStoreId: packetStoreIds) {
			REQUIRE(storageAndRetrieval.getPacketStore(packetStoreId).storageEnabled == false);
		}

		ServiceTests::reset();
		Services.reset();
	}
}

TEST_CASE("Executing on packet stores through an invalid delegate") {
	constexpr NumOfPacketStores AllPacketStores = 0;
	Message request(StorageAndRetrievalService::ServiceType,
	                StorageAndRetrievalService::MessageType::EnableStorageInPacketStores, Message::TC, ApplicationId);
	request.appendUint16(AllPacketStores);

	storageAndRetrieval.executeOnPacketStores(request, etl::delegate<void(PacketStore&)>());

	CHECK(request.readPosition == 0);
	CHECK(ServiceTests::count() == 0);

	ServiceTests::reset();
	Services.reset();
}

TEST_CASE("Changing the open retrieval start-time-tag") {
	SECTION("Successful change of the start-time-tag") {
		initializePacketStores();
		REQUIRE(storageAndRetrieval.currentNumberOfPacketStores() == 4);
		auto packetStoreIds = validPacketStoreIds();
		padWithZeros(packetStoreIds);

		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::ChangeOpenRetrievalStartingTime, Message::TC, 1);

		Time::DefaultCUC startTimeTag(200);
		NumOfPacketStores numOfPacketStores = 2;
		request.append<Time::DefaultCUC>(startTimeTag);
		request.appendUint16(numOfPacketStores);

		for (auto& packetStoreId: packetStoreIds) {
			REQUIRE(storageAndRetrieval.getPacketStore(packetStoreId).openRetrievalStartTimeTag == Time::DefaultCUC(0));
			storageAndRetrieval.getPacketStore(packetStoreId).openRetrievalStatus = PacketStore::Suspended;
			request.appendString(packetStoreId);
		}

		MessageParser::execute(request);

		CHECK(ServiceTests::count() == 0);
		REQUIRE(storageAndRetrieval.getPacketStore(packetStoreIds[0]).openRetrievalStartTimeTag == Time::DefaultCUC(200));
		REQUIRE(storageAndRetrieval.getPacketStore(packetStoreIds[1]).openRetrievalStartTimeTag == Time::DefaultCUC(200));
		REQUIRE(storageAndRetrieval.getPacketStore(packetStoreIds[2]).openRetrievalStartTimeTag == Time::DefaultCUC(0));
		REQUIRE(storageAndRetrieval.getPacketStore(packetStoreIds[3]).openRetrievalStartTimeTag == Time::DefaultCUC(0));

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("Start time tag in the future") {
		constexpr auto TimeAhead = std::chrono::seconds(1);
		constexpr uint64_t RejectedRequests = 1;
		initializePacketStores();
		const auto PacketStoreIds = validPacketStoreIds();
		const PacketStoreId& packetStoreId = PacketStoreIds[0];

		executeForPacketStore(StorageAndRetrievalService::MessageType::ChangeOpenRetrievalStartingTime,
		                      TimeGetter::getCurrentTimeDefaultCUC() + TimeAhead, packetStoreId);

		CHECK(ServiceTests::count() == RejectedRequests);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::NewStartTimeTagIsInTheFuture) == RejectedRequests);
		REQUIRE(storageAndRetrieval.getPacketStore(packetStoreId).openRetrievalStartTimeTag == Time::DefaultCUC());

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("Failed change of the start-time-tag") {
		initializePacketStores();
		REQUIRE(storageAndRetrieval.currentNumberOfPacketStores() == 4);
		auto correctPacketStoreIds = validPacketStoreIds();
		auto wrongPacketStoreIds = invalidPacketStoreIds();
		padWithZeros(correctPacketStoreIds);

		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::ChangeOpenRetrievalStartingTime, Message::TC, 1);

		Time::DefaultCUC startTimeTag(200);
		NumOfPacketStores numOfPacketStores = 6;
		request.append<Time::DefaultCUC>(startTimeTag);
		request.appendUint16(numOfPacketStores);

		for (int i = 0; i < numOfPacketStores / 2; i++) {
			auto packetStoreId = correctPacketStoreIds[i];
			REQUIRE(storageAndRetrieval.getPacketStore(packetStoreId).openRetrievalStartTimeTag == Time::DefaultCUC(0));
			storageAndRetrieval.getPacketStore(packetStoreId).openRetrievalStatus = PacketStore::InProgress;
			request.appendString(packetStoreId);
		}

		for (int i = 0; i < numOfPacketStores / 2; i++) {
			auto packetStoreId = wrongPacketStoreIds[i];
			REQUIRE(not storageAndRetrieval.packetStoreExists(packetStoreId));
			request.appendString(packetStoreId);
		}

		MessageParser::execute(request);

		CHECK(ServiceTests::count() == 6);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::NonExistingPacketStore) == 3);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::SetPacketStoreWithOpenRetrievalInProgress) == 3);

		REQUIRE(storageAndRetrieval.getPacketStore(correctPacketStoreIds[0]).openRetrievalStartTimeTag == Time::DefaultCUC(0));
		REQUIRE(storageAndRetrieval.getPacketStore(correctPacketStoreIds[1]).openRetrievalStartTimeTag == Time::DefaultCUC(0));
		REQUIRE(storageAndRetrieval.getPacketStore(correctPacketStoreIds[2]).openRetrievalStartTimeTag == Time::DefaultCUC(0));
		REQUIRE(storageAndRetrieval.getPacketStore(correctPacketStoreIds[3]).openRetrievalStartTimeTag == Time::DefaultCUC(0));

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("Change of the start-time-tag of all packet stores, some with the open retrieval in progress") {
		initializePacketStores();
		REQUIRE(storageAndRetrieval.currentNumberOfPacketStores() == 4);
		auto packetStoreIds = validPacketStoreIds();
		padWithZeros(packetStoreIds);

		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::ChangeOpenRetrievalStartingTime, Message::TC, 1);

		Time::DefaultCUC startTimeTag(200);
		NumOfPacketStores numOfPacketStores = 0;
		request.append<Time::DefaultCUC>(startTimeTag);
		request.appendUint16(numOfPacketStores);

		for (auto& packetStoreId: packetStoreIds) {
			REQUIRE(storageAndRetrieval.getPacketStore(packetStoreId).openRetrievalStartTimeTag == Time::DefaultCUC(0));
			storageAndRetrieval.getPacketStore(packetStoreId).openRetrievalStatus = PacketStore::Suspended;
		}
		storageAndRetrieval.getPacketStore(packetStoreIds[2]).openRetrievalStatus = PacketStore::InProgress;
		storageAndRetrieval.getPacketStore(packetStoreIds[3]).openRetrievalStatus = PacketStore::InProgress;

		MessageParser::execute(request);

		// Requirement 6.15.3.4.2j: only the suspended packet stores get the new tag, without a failure report for the
		// others
		CHECK(ServiceTests::hasNoErrors());
		CHECK(ServiceTests::count() == 0);

		REQUIRE(storageAndRetrieval.getPacketStore(packetStoreIds[0]).openRetrievalStartTimeTag == Time::DefaultCUC(200));
		REQUIRE(storageAndRetrieval.getPacketStore(packetStoreIds[1]).openRetrievalStartTimeTag == Time::DefaultCUC(200));
		REQUIRE(storageAndRetrieval.getPacketStore(packetStoreIds[2]).openRetrievalStartTimeTag == Time::DefaultCUC(0));
		REQUIRE(storageAndRetrieval.getPacketStore(packetStoreIds[3]).openRetrievalStartTimeTag == Time::DefaultCUC(0));

		ServiceTests::reset();
		Services.reset();
	}
}

TEST_CASE("Resuming the open retrieval process") {
	SECTION("Successful resuming of the open retrieval") {
		constexpr uint64_t ResumedPackets = 11;
		constexpr uint64_t NewlyStoredPackets = 1;
		constexpr uint64_t Ps2StartTimeTag = 5;
		constexpr uint64_t Ps25StartTimeTag = 4;
		constexpr uint64_t Ps799StartTimeTag = 0;
		constexpr uint64_t NewPacketTime = 60;
		constexpr NumOfPacketStores AllPacketStores = 0;
		initializePacketStores();
		addTelemetryPacketsInPacketStores();
		REQUIRE(storageAndRetrieval.currentNumberOfPacketStores() == 4);
		auto packetStoreIds = validPacketStoreIds();
		padWithZeros(packetStoreIds);

		// Packet timestamps per store: ps2 {2,4,5,7,9,11}, ps25 {0,1,4,15,22}, ps799 {4,7,9,14}
		storageAndRetrieval.getPacketStore(packetStoreIds[0]).openRetrievalStartTimeTag = Time::DefaultCUC(Ps2StartTimeTag);
		storageAndRetrieval.getPacketStore(packetStoreIds[1]).openRetrievalStartTimeTag = Time::DefaultCUC(Ps25StartTimeTag);
		storageAndRetrieval.getPacketStore(packetStoreIds[2]).openRetrievalStartTimeTag = Time::DefaultCUC(Ps799StartTimeTag);

		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::ResumeOpenRetrievalOfPacketStores, Message::TC, 1);

		NumOfPacketStores numOfPacketStores = 3;
		request.appendUint16(numOfPacketStores);
		for (auto& packetStoreId: packetStoreIds) {
			storageAndRetrieval.getPacketStore(packetStoreId).byTimeRangeRetrievalStatusEnabled = false;
			storageAndRetrieval.getPacketStore(packetStoreId).openRetrievalStatus = PacketStore::Suspended;
			request.appendString(packetStoreId);
		}
		const auto ResumedPacketStoreIds = etl::span(packetStoreIds).first(numOfPacketStores);

		MessageParser::execute(request);

		CHECK(ServiceTests::hasNoErrors());
		// ps2 releases {5,7,9,11}, ps25 releases {4,15,22} and ps799 releases {4,7,9,14}
		CHECK(ServiceTests::count() == ResumedPackets);
		uint64_t releasedMessage = 0;
		releasedMessage = checkReleasedPacketTimes(releasedMessage, packetStoreIds[0], timestamps1, Time::DefaultCUC(Ps2StartTimeTag));
		releasedMessage = checkReleasedPacketTimes(releasedMessage, packetStoreIds[1], timestamps2, Time::DefaultCUC(Ps25StartTimeTag));
		releasedMessage = checkReleasedPacketTimes(releasedMessage, packetStoreIds[2], timestamps3, Time::DefaultCUC(Ps799StartTimeTag));
		CHECK(releasedMessage == ResumedPackets);
		REQUIRE(storageAndRetrieval.getPacketStore(packetStoreIds[0]).openRetrievalStatus == PacketStore::InProgress);
		REQUIRE(storageAndRetrieval.getPacketStore(packetStoreIds[1]).openRetrievalStatus == PacketStore::InProgress);
		REQUIRE(storageAndRetrieval.getPacketStore(packetStoreIds[2]).openRetrievalStatus == PacketStore::InProgress);
		REQUIRE(storageAndRetrieval.getPacketStore(packetStoreIds[3]).openRetrievalStatus == PacketStore::Suspended);

		// The start time tags have moved to the newest released packets, per requirement 6.15.3.4.1c
		for (const auto& packetStoreId: ResumedPacketStoreIds) {
			auto& packetStore = storageAndRetrieval.getPacketStore(packetStoreId);
			REQUIRE(packetStore.openRetrievalStartTimeTag == packetStore.storedTelemetryPackets.back().first);
		}

		// While the open retrieval is in progress, a newly stored packet is released upon storage
		Message newTelemetry(StorageAndRetrievalService::ServiceType,
		                     StorageAndRetrievalService::MessageType::PacketStoreConfigurationReport, Message::TM,
		                     ApplicationId);
		selectReportInPacketStore(newTelemetry, packetStoreIds[0]);
		storageAndRetrieval.storeTelemetry(newTelemetry, Time::DefaultCUC(NewPacketTime));
		CHECK(ServiceTests::count() == ResumedPackets + NewlyStoredPackets);

		// Consecutive suspend and resume operations cause no gap or overlap: no packet is released twice
		Message suspendRequest(StorageAndRetrievalService::ServiceType,
		                       StorageAndRetrievalService::MessageType::SuspendOpenRetrievalOfPacketStores,
		                       Message::TC, 1);
		suspendRequest.appendUint16(AllPacketStores);
		MessageParser::execute(suspendRequest);

		Message secondResumeRequest(StorageAndRetrievalService::ServiceType,
		                            StorageAndRetrievalService::MessageType::ResumeOpenRetrievalOfPacketStores,
		                            Message::TC, 1);
		secondResumeRequest.appendUint16(numOfPacketStores);
		for (const auto& packetStoreId: ResumedPacketStoreIds) {
			secondResumeRequest.appendString(packetStoreId);
		}
		MessageParser::execute(secondResumeRequest);

		CHECK(ServiceTests::hasNoErrors());
		CHECK(ServiceTests::count() == ResumedPackets + NewlyStoredPackets);

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("Failed resuming of the open retrieval") {
		initializePacketStores();
		REQUIRE(storageAndRetrieval.currentNumberOfPacketStores() == 4);
		auto correctPacketStoreIds = validPacketStoreIds();
		auto wrongPacketStoreIds = invalidPacketStoreIds();
		padWithZeros(correctPacketStoreIds);

		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::ResumeOpenRetrievalOfPacketStores, Message::TC, 1);

		NumOfPacketStores numOfPacketStores = 6;
		request.appendUint16(numOfPacketStores);

		for (int i = 0; i < numOfPacketStores / 2; i++) {
			auto packetStoreId = correctPacketStoreIds[i];
			setByTimeRangeRetrievalStatus(storageAndRetrieval.getPacketStore(packetStoreId), true);
			storageAndRetrieval.getPacketStore(packetStoreId).openRetrievalStatus = PacketStore::Suspended;
			request.appendString(packetStoreId);
		}
		storageAndRetrieval.getPacketStore(correctPacketStoreIds[3]).openRetrievalStatus = PacketStore::Suspended;

		for (int i = 0; i < numOfPacketStores / 2; i++) {
			auto packetStoreId = wrongPacketStoreIds[i];
			REQUIRE(not storageAndRetrieval.packetStoreExists(packetStoreId));
			request.appendString(packetStoreId);
		}

		MessageParser::execute(request);

		CHECK(ServiceTests::count() == 6);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::NonExistingPacketStore) == 3);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::SetPacketStoreWithByTimeRangeRetrieval) == 3);

		REQUIRE(storageAndRetrieval.getPacketStore(correctPacketStoreIds[0]).openRetrievalStatus ==
		        PacketStore::Suspended);
		REQUIRE(storageAndRetrieval.getPacketStore(correctPacketStoreIds[1]).openRetrievalStatus ==
		        PacketStore::Suspended);
		REQUIRE(storageAndRetrieval.getPacketStore(correctPacketStoreIds[2]).openRetrievalStatus ==
		        PacketStore::Suspended);
		REQUIRE(storageAndRetrieval.getPacketStore(correctPacketStoreIds[3]).openRetrievalStatus ==
		        PacketStore::Suspended);

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("Resuming the open retrieval of all packet stores, some with a by-time-range retrieval") {
		constexpr uint64_t ResumedPackets = 11;
		initializePacketStores();
		addTelemetryPacketsInPacketStores();
		REQUIRE(storageAndRetrieval.currentNumberOfPacketStores() == 4);
		auto packetStoreIds = validPacketStoreIds();
		padWithZeros(packetStoreIds);

		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::ResumeOpenRetrievalOfPacketStores, Message::TC, 1);

		NumOfPacketStores numOfPacketStores = 0;
		request.appendUint16(numOfPacketStores);

		for (auto& packetStoreId: packetStoreIds) {
			storageAndRetrieval.getPacketStore(packetStoreId).byTimeRangeRetrievalStatusEnabled = false;
			storageAndRetrieval.getPacketStore(packetStoreId).openRetrievalStatus = PacketStore::Suspended;
		}
		setByTimeRangeRetrievalStatus(storageAndRetrieval.getPacketStore(packetStoreIds[2]), true);
		setByTimeRangeRetrievalStatus(storageAndRetrieval.getPacketStore(packetStoreIds[3]), true);

		MessageParser::execute(request);

		// The packet stores with a by-time-range retrieval are skipped without a failure report, and ps2 and ps25
		// release all their packets
		CHECK(ServiceTests::hasNoErrors());
		CHECK(ServiceTests::count() == ResumedPackets);
		uint64_t releasedMessage = 0;
		releasedMessage = checkReleasedPacketTimes(releasedMessage, packetStoreIds[0], timestamps1, Time::DefaultCUC());
		releasedMessage = checkReleasedPacketTimes(releasedMessage, packetStoreIds[1], timestamps2, Time::DefaultCUC());
		CHECK(releasedMessage == ResumedPackets);

		// After the packets stored before the request execution have been released, the open retrieval status of
		// each packet store returns to "suspended", per requirement 6.15.3.4.3h
		REQUIRE(storageAndRetrieval.getPacketStore(packetStoreIds[0]).openRetrievalStatus == PacketStore::Suspended);
		REQUIRE(storageAndRetrieval.getPacketStore(packetStoreIds[1]).openRetrievalStatus == PacketStore::Suspended);
		REQUIRE(storageAndRetrieval.getPacketStore(packetStoreIds[2]).openRetrievalStatus == PacketStore::Suspended);
		REQUIRE(storageAndRetrieval.getPacketStore(packetStoreIds[3]).openRetrievalStatus == PacketStore::Suspended);

		ServiceTests::reset();
		Services.reset();
	}
}

TEST_CASE("Open retrieval of packets that share a time stamp") {
	constexpr uint64_t PacketTime = 30;
	constexpr uint16_t FirstPacket = 0;
	initializePacketStores();
	const auto PacketStoreIds = validPacketStoreIds();
	const PacketStoreId& packetStoreId = PacketStoreIds[0];
	auto& packetStore = storageAndRetrieval.getPacketStore(packetStoreId);
	const Message Telemetry(StorageAndRetrievalService::ServiceType,
	                        StorageAndRetrievalService::MessageType::PacketStoreConfigurationReport, Message::TM,
	                        ApplicationId);
	selectReportInPacketStore(Telemetry, packetStoreId);
	packetStore.openRetrievalStatus = PacketStore::InProgress;

	SECTION("Each packet is released once") {
		constexpr uint16_t PacketsPerBatch = 2;
		constexpr uint16_t SecondBatch = FirstPacket + PacketsPerBatch;
		constexpr uint16_t StoredPackets = SecondBatch + PacketsPerBatch;
		uint64_t releasedPackets = 0;

		storeTelemetryPackets(Telemetry, Time::DefaultCUC(PacketTime), PacketsPerBatch, FirstPacket);
		releasedPackets = checkReleasedPackets(releasedPackets, packetStoreId, FirstPacket, PacketsPerBatch);

		executeForPacketStore(StorageAndRetrievalService::MessageType::SuspendOpenRetrievalOfPacketStores, packetStoreId);
		storeTelemetryPackets(Telemetry, Time::DefaultCUC(PacketTime), PacketsPerBatch, SecondBatch);
		CHECK(ServiceTests::count() == releasedPackets);

		executeForPacketStore(StorageAndRetrievalService::MessageType::ResumeOpenRetrievalOfPacketStores, packetStoreId);
		releasedPackets = checkReleasedPackets(releasedPackets, packetStoreId, SecondBatch, PacketsPerBatch);

		// Setting the start time tag again retrieves every packet stored at it
		executeForPacketStore(StorageAndRetrievalService::MessageType::SuspendOpenRetrievalOfPacketStores, packetStoreId);
		executeForPacketStore(StorageAndRetrievalService::MessageType::ChangeOpenRetrievalStartingTime,
		                      Time::DefaultCUC(PacketTime), packetStoreId);
		executeForPacketStore(StorageAndRetrievalService::MessageType::ResumeOpenRetrievalOfPacketStores, packetStoreId);
		CHECK(ServiceTests::hasNoErrors());
		checkReleasedPackets(releasedPackets, packetStoreId, FirstPacket, StoredPackets);

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("Released packets that a circular packet store overwrites") {
		constexpr uint16_t NewPackets = 1;
		constexpr uint16_t NewPacket = FirstPacket + ECSSMaxPacketStoreSize;
		uint64_t releasedPackets = 0;
		REQUIRE(packetStore.packetStoreType == PacketStore::Circular);
		storeTelemetryPackets(Telemetry, Time::DefaultCUC(PacketTime), ECSSMaxPacketStoreSize, FirstPacket);
		releasedPackets = checkReleasedPackets(releasedPackets, packetStoreId, FirstPacket, ECSSMaxPacketStoreSize);

		// The new packet overwrites the oldest released one, and only the new packet is retrieved on resumption
		executeForPacketStore(StorageAndRetrievalService::MessageType::SuspendOpenRetrievalOfPacketStores, packetStoreId);
		storeTelemetryPackets(Telemetry, Time::DefaultCUC(PacketTime), NewPackets, NewPacket);
		executeForPacketStore(StorageAndRetrievalService::MessageType::ResumeOpenRetrievalOfPacketStores, packetStoreId);

		CHECK(ServiceTests::hasNoErrors());
		checkReleasedPackets(releasedPackets, packetStoreId, NewPacket, NewPackets);

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("Packets stored after the deletion of released packets") {
		constexpr uint16_t ReleasedPackets = 2;
		constexpr uint16_t NewPackets = 1;
		constexpr uint16_t NewPacket = FirstPacket + ReleasedPackets;
		storeTelemetryPackets(Telemetry, Time::DefaultCUC(PacketTime), ReleasedPackets, FirstPacket);
		executeForPacketStore(StorageAndRetrievalService::MessageType::SuspendOpenRetrievalOfPacketStores, packetStoreId);
		executeForPacketStore(StorageAndRetrievalService::MessageType::DeletePacketStoreContent,
		                      Time::DefaultCUC(PacketTime), packetStoreId);
		REQUIRE(packetStore.storedTelemetryPackets.empty());

		storeTelemetryPackets(Telemetry, Time::DefaultCUC(PacketTime), NewPackets, NewPacket);
		executeForPacketStore(StorageAndRetrievalService::MessageType::ResumeOpenRetrievalOfPacketStores, packetStoreId);

		CHECK(ServiceTests::hasNoErrors());
		checkReleasedPackets(ReleasedPackets, packetStoreId, NewPacket, NewPackets);

		ServiceTests::reset();
		Services.reset();
	}
}

TEST_CASE("Retrieved packets keep the time tag of their report") {
	constexpr auto RetrievalDelay = std::chrono::seconds(10);
	constexpr uint64_t RetrievedPackets = 1;
	initializePacketStores();
	const auto PacketStoreIds = validPacketStoreIds();
	const PacketStoreId& packetStoreId = PacketStoreIds[0];
	Message telemetry(StorageAndRetrievalService::ServiceType,
	                  StorageAndRetrievalService::MessageType::PacketStoreConfigurationReport, Message::TM,
	                  ApplicationId);
	selectReportInPacketStore(telemetry, packetStoreId);
	telemetry.finalize();
	storageAndRetrieval.storeTelemetry(telemetry, telemetry.timeTag);

	UTCTimestamp retrievalTime = ServiceTests::getMockTime();
	retrievalTime += RetrievalDelay;
	ServiceTests::setMockTime(retrievalTime);
	executeForPacketStore(StorageAndRetrievalService::MessageType::ResumeOpenRetrievalOfPacketStores, packetStoreId);

	CHECK(ServiceTests::hasNoErrors());
	REQUIRE(ServiceTests::count() == RetrievedPackets);
	CHECK(ServiceTests::get(0).timeTag == telemetry.timeTag);
	CHECK(ServiceTests::get(0).timeTag != TimeGetter::getCurrentTimeDefaultCUC());

	ServiceTests::reset();
	Services.reset();
}

TEST_CASE("Suspending the open retrieval process") {
	SECTION("Successful suspension of the open retrieval") {
		initializePacketStores();
		REQUIRE(storageAndRetrieval.currentNumberOfPacketStores() == 4);
		auto packetStoreIds = validPacketStoreIds();
		padWithZeros(packetStoreIds);

		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::SuspendOpenRetrievalOfPacketStores, Message::TC, 1);

		NumOfPacketStores numOfPacketStores = 3;
		request.appendUint16(numOfPacketStores);
		for (auto& packetStoreId: packetStoreIds) {
			storageAndRetrieval.getPacketStore(packetStoreId).openRetrievalStatus = PacketStore::InProgress;
			request.appendString(packetStoreId);
		}

		MessageParser::execute(request);

		CHECK(ServiceTests::count() == 0);
		REQUIRE(storageAndRetrieval.getPacketStore(packetStoreIds[0]).openRetrievalStatus == PacketStore::Suspended);
		REQUIRE(storageAndRetrieval.getPacketStore(packetStoreIds[1]).openRetrievalStatus == PacketStore::Suspended);
		REQUIRE(storageAndRetrieval.getPacketStore(packetStoreIds[2]).openRetrievalStatus == PacketStore::Suspended);
		REQUIRE(storageAndRetrieval.getPacketStore(packetStoreIds[3]).openRetrievalStatus == PacketStore::InProgress);

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("Failed suspension of the open retrieval") {
		initializePacketStores();
		REQUIRE(storageAndRetrieval.currentNumberOfPacketStores() == 4);
		auto correctPacketStoreIds = validPacketStoreIds();
		auto wrongPacketStoreIds = invalidPacketStoreIds();
		padWithZeros(correctPacketStoreIds);

		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::SuspendOpenRetrievalOfPacketStores, Message::TC, 1);

		NumOfPacketStores numOfPacketStores = 6;
		request.appendUint16(numOfPacketStores);

		for (int i = 0; i < numOfPacketStores / 2; i++) {
			auto packetStoreId = correctPacketStoreIds[i];
			storageAndRetrieval.getPacketStore(packetStoreId).openRetrievalStatus = PacketStore::InProgress;
			request.appendString(packetStoreId);
		}
		storageAndRetrieval.getPacketStore(correctPacketStoreIds[3]).openRetrievalStatus = PacketStore::InProgress;

		for (int i = 0; i < numOfPacketStores / 2; i++) {
			auto packetStoreId = wrongPacketStoreIds[i];
			REQUIRE(not storageAndRetrieval.packetStoreExists(packetStoreId));
			request.appendString(packetStoreId);
		}

		MessageParser::execute(request);

		CHECK(ServiceTests::count() == 3);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::NonExistingPacketStore) == 3);

		REQUIRE(storageAndRetrieval.getPacketStore(correctPacketStoreIds[0]).openRetrievalStatus ==
		        PacketStore::Suspended);
		REQUIRE(storageAndRetrieval.getPacketStore(correctPacketStoreIds[1]).openRetrievalStatus ==
		        PacketStore::Suspended);
		REQUIRE(storageAndRetrieval.getPacketStore(correctPacketStoreIds[2]).openRetrievalStatus ==
		        PacketStore::Suspended);
		REQUIRE(storageAndRetrieval.getPacketStore(correctPacketStoreIds[3]).openRetrievalStatus ==
		        PacketStore::InProgress);

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("Successful attempt to suspend the open retrieval of all packet stores") {
		initializePacketStores();
		REQUIRE(storageAndRetrieval.currentNumberOfPacketStores() == 4);
		auto packetStoreIds = validPacketStoreIds();
		padWithZeros(packetStoreIds);

		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::SuspendOpenRetrievalOfPacketStores, Message::TC, 1);

		NumOfPacketStores numOfPacketStores = 0;
		request.appendUint16(numOfPacketStores);

		for (auto& packetStoreId: packetStoreIds) {
			REQUIRE(storageAndRetrieval.packetStoreExists(packetStoreId));
			storageAndRetrieval.getPacketStore(packetStoreId).openRetrievalStatus = PacketStore::InProgress;
		}

		MessageParser::execute(request);

		CHECK(ServiceTests::count() == 0);

		REQUIRE(storageAndRetrieval.getPacketStore(packetStoreIds[0]).openRetrievalStatus == PacketStore::Suspended);
		REQUIRE(storageAndRetrieval.getPacketStore(packetStoreIds[1]).openRetrievalStatus == PacketStore::Suspended);
		REQUIRE(storageAndRetrieval.getPacketStore(packetStoreIds[2]).openRetrievalStatus == PacketStore::Suspended);
		REQUIRE(storageAndRetrieval.getPacketStore(packetStoreIds[3]).openRetrievalStatus == PacketStore::Suspended);

		ServiceTests::reset();
		Services.reset();
	}
}

TEST_CASE("Starting the by-time-range retrieval of packet stores") {
	SECTION("Successful starting of the by-time-range retrieval") {
		constexpr uint64_t RetrievedPackets = 9;
		initializePacketStores();
		addTelemetryPacketsInPacketStores();
		INFO("Actual number of packet stores: " << storageAndRetrieval.currentNumberOfPacketStores());
		REQUIRE(storageAndRetrieval.currentNumberOfPacketStores() == 4);
		auto packetStoreIds = validPacketStoreIds();
		padWithZeros(packetStoreIds);

		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::StartByTimeRangeRetrieval, Message::TC, 1);

		NumOfPacketStores numOfPacketStores = 3;
		request.appendUint16(numOfPacketStores);

		// Packet timestamps per store: ps2 {2,4,5,7,9,11}, ps25 {0,1,4,15,22}, ps799 {4,7,9,14}
		Time::DefaultCUC timeTags1[3] = {Time::DefaultCUC(4), Time::DefaultCUC(1), Time::DefaultCUC(9)};
		Time::DefaultCUC timeTags2[3] = {Time::DefaultCUC(9), Time::DefaultCUC(15), Time::DefaultCUC(100)};

		for (int i = 0; i < numOfPacketStores; i++) {
			auto& packetStoreId = packetStoreIds[i];
			storageAndRetrieval.getPacketStore(packetStoreId).openRetrievalStatus = PacketStore::Suspended;
			storageAndRetrieval.getPacketStore(packetStoreId).byTimeRangeRetrievalStatusEnabled = false;
			request.appendString(packetStoreId);
			request.append<Time::DefaultCUC>(timeTags1[i]);
			request.append<Time::DefaultCUC>(timeTags2[i]);
		}

		MessageParser::execute(request);

		CHECK(ServiceTests::hasNoErrors());
		// ps2 releases {4,5,7,9}, ps25 releases {1,4,15} and ps799 releases {9,14}
		CHECK(ServiceTests::count() == RetrievedPackets);
		uint64_t releasedMessage = 0;
		releasedMessage = checkReleasedPacketTimes(releasedMessage, packetStoreIds[0], timestamps1, timeTags1[0], timeTags2[0]);
		releasedMessage = checkReleasedPacketTimes(releasedMessage, packetStoreIds[1], timestamps2, timeTags1[1], timeTags2[1]);
		releasedMessage = checkReleasedPacketTimes(releasedMessage, packetStoreIds[2], timestamps3, timeTags1[2], timeTags2[2]);
		CHECK(releasedMessage == RetrievedPackets);

		// The synchronous retrieval has completed, so the by-time-range retrieval status is back to "disabled"
		for (const auto& packetStoreId: packetStoreIds) {
			checkByTimeRangeRetrievalDisabled(packetStoreId);
		}

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("Failed starting of the by-time-range retrieval") {
		initializePacketStores();
		REQUIRE(storageAndRetrieval.currentNumberOfPacketStores() == 4);
		auto correctPacketStoreIds = validPacketStoreIds();
		auto wrongPacketStoreIds = invalidPacketStoreIds();
		padWithZeros(correctPacketStoreIds);

		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::StartByTimeRangeRetrieval, Message::TC, 1);

		NumOfPacketStores numOfPacketStores = 6;
		request.appendUint16(numOfPacketStores);

		for (int i = 0; i < numOfPacketStores / 2; i++) {
			auto packetStoreId = correctPacketStoreIds[i];
			storageAndRetrieval.getPacketStore(packetStoreId).openRetrievalStatus =
			    (i % 2 == 0) ? PacketStore::Suspended : PacketStore::InProgress;
			setByTimeRangeRetrievalStatus(storageAndRetrieval.getPacketStore(packetStoreId), i % 2 == 0);

			request.appendString(packetStoreId);
			Time::DefaultCUC timeTag1(20);
			Time::DefaultCUC timeTag2(40);
			request.append<Time::DefaultCUC>(timeTag1);
			request.append<Time::DefaultCUC>(timeTag2);
		}
		storageAndRetrieval.getPacketStore(correctPacketStoreIds[3]).byTimeRangeRetrievalStatusEnabled = false;

		for (int i = 0; i < numOfPacketStores / 2; i++) {
			auto packetStoreId = wrongPacketStoreIds[i];
			REQUIRE(not storageAndRetrieval.packetStoreExists(packetStoreId));
			request.appendString(packetStoreId);
			Time::DefaultCUC timeTag1(20);
			Time::DefaultCUC timeTag2(40);
			request.append<Time::DefaultCUC>(timeTag1);
			request.append<Time::DefaultCUC>(timeTag2);
		}

		MessageParser::execute(request);

		CHECK(ServiceTests::count() == 6);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::NonExistingPacketStore) == 3);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::ByTimeRangeRetrievalAlreadyEnabled) == 2);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::GetPacketStoreWithOpenRetrievalInProgress) == 1);

		const Time::DefaultCUC EnabledRetrievalEndTime = TimeGetter::getCurrentTimeDefaultCUC() + RetrievalTimeLeft;
		for (int i = 0; i < numOfPacketStores / 2; i++) {
			auto& packetStore = storageAndRetrieval.getPacketStore(correctPacketStoreIds[i]);
			REQUIRE(packetStore.byTimeRangeRetrievalStatusEnabled == (i % 2 == 0));
			REQUIRE(packetStore.retrievalStartTime == Time::DefaultCUC(0));
			REQUIRE(packetStore.retrievalEndTime == ((i % 2 == 0) ? EnabledRetrievalEndTime : Time::DefaultCUC(0)));
		}
		REQUIRE(storageAndRetrieval.getPacketStore(correctPacketStoreIds[3]).byTimeRangeRetrievalStatusEnabled == false);
		REQUIRE(storageAndRetrieval.getPacketStore(correctPacketStoreIds[3]).retrievalStartTime == Time::DefaultCUC(0));

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("Invalid window requested") {
		initializePacketStores();
		REQUIRE(storageAndRetrieval.currentNumberOfPacketStores() == 4);
		auto packetStoreIds = validPacketStoreIds();
		padWithZeros(packetStoreIds);

		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::StartByTimeRangeRetrieval, Message::TC, 1);

		NumOfPacketStores numOfPacketStores = 3;
		request.appendUint16(numOfPacketStores);

		for (auto& packetStoreId: packetStoreIds) {
			storageAndRetrieval.getPacketStore(packetStoreId).openRetrievalStatus = PacketStore::Suspended;
			storageAndRetrieval.getPacketStore(packetStoreId).byTimeRangeRetrievalStatusEnabled = false;
			request.appendString(packetStoreId);
			Time::DefaultCUC timeTag1(90);
			Time::DefaultCUC timeTag2(20);
			request.append<Time::DefaultCUC>(timeTag1);
			request.append<Time::DefaultCUC>(timeTag2);
		}

		MessageParser::execute(request);

		CHECK(ServiceTests::count() == 3);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::InvalidTimeWindow) == 3);

		REQUIRE(storageAndRetrieval.getPacketStore(packetStoreIds[0]).byTimeRangeRetrievalStatusEnabled == false);
		REQUIRE(storageAndRetrieval.getPacketStore(packetStoreIds[1]).byTimeRangeRetrievalStatusEnabled == false);
		REQUIRE(storageAndRetrieval.getPacketStore(packetStoreIds[2]).byTimeRangeRetrievalStatusEnabled == false);
		REQUIRE(storageAndRetrieval.getPacketStore(packetStoreIds[3]).byTimeRangeRetrievalStatusEnabled == false);

		for (auto& packetStoreId: packetStoreIds) {
			REQUIRE(storageAndRetrieval.getPacketStore(packetStoreId).retrievalStartTime == Time::DefaultCUC(0));
		}

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("Time window in the past with no packets stored inside it") {
		constexpr uint64_t WindowStartTime = 20;
		constexpr uint64_t PastWindowEndTime = 60;
		constexpr auto TimeBeyondCurrentTime = std::chrono::seconds(100);
		constexpr uint64_t RejectedInstructions = 1;
		initializePacketStores();
		REQUIRE(storageAndRetrieval.currentNumberOfPacketStores() == 4);
		auto packetStoreIds = validPacketStoreIds();
		padWithZeros(packetStoreIds);

		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::StartByTimeRangeRetrieval, Message::TC, 1);

		NumOfPacketStores numOfPacketStores = 2;
		request.appendUint16(numOfPacketStores);

		// The packet stores are empty, so a time window that lies entirely in the past cannot yield any packet
		request.appendString(packetStoreIds[0]);
		request.append<Time::DefaultCUC>(Time::DefaultCUC(WindowStartTime));
		request.append<Time::DefaultCUC>(Time::DefaultCUC(PastWindowEndTime));

		// A time window that extends beyond the current time is accepted, since packets can still be stored in it
		const Time::DefaultCUC FutureWindowEndTime = TimeGetter::getCurrentTimeDefaultCUC() + TimeBeyondCurrentTime;
		request.appendString(packetStoreIds[1]);
		request.append<Time::DefaultCUC>(Time::DefaultCUC(WindowStartTime));
		request.append<Time::DefaultCUC>(FutureWindowEndTime);

		MessageParser::execute(request);

		CHECK(ServiceTests::count() == RejectedInstructions);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::ByTimeRangeRetrievalTimeWindowInThePast) == RejectedInstructions);
		checkByTimeRangeRetrievalDisabled(packetStoreIds[0]);
		const auto& acceptedPacketStore = storageAndRetrieval.getPacketStore(packetStoreIds[1]);
		REQUIRE(acceptedPacketStore.byTimeRangeRetrievalStatusEnabled);
		REQUIRE(acceptedPacketStore.retrievalStartTime == Time::DefaultCUC(WindowStartTime));
		REQUIRE(acceptedPacketStore.retrievalEndTime == FutureWindowEndTime);

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("Time window that ends in the future") {
		constexpr NumOfPacketStores RequestedPacketStores = 2;
		constexpr auto WindowLength = std::chrono::seconds(10);
		constexpr auto StorageDelay = std::chrono::seconds(1);
		constexpr uint64_t PacketsInsideWindow = 1;
		initializePacketStores();
		const auto PacketStoreIds = validPacketStoreIds();
		const auto RequestedPacketStoreIds = etl::span(PacketStoreIds).first<RequestedPacketStores>();
		Message telemetry(StorageAndRetrievalService::ServiceType,
		                  StorageAndRetrievalService::MessageType::PacketStoreConfigurationReport, Message::TM,
		                  ApplicationId);
		selectReportInPacketStore(telemetry, PacketStoreIds[0]);

		const Time::DefaultCUC WindowStart = TimeGetter::getCurrentTimeDefaultCUC();
		const Time::DefaultCUC WindowEnd = WindowStart + WindowLength;
		for (const auto& packetStoreId: RequestedPacketStoreIds) {
			startByTimeRangeRetrieval(packetStoreId, WindowStart, WindowEnd);
		}

		// Only the first packet store selects the report
		storageAndRetrieval.storeTelemetry(telemetry, WindowStart + StorageDelay);
		CHECK(ServiceTests::count() == PacketsInsideWindow);
		CHECK(ServiceTests::getVirtualChannel(0) == storageAndRetrieval.getPacketStore(PacketStoreIds[0]).virtualChannel);
		for (const auto& packetStoreId: RequestedPacketStoreIds) {
			const auto& packetStore = storageAndRetrieval.getPacketStore(packetStoreId);
			REQUIRE(packetStore.byTimeRangeRetrievalStatusEnabled);
			REQUIRE(packetStore.retrievalStartTime == WindowStart);
			REQUIRE(packetStore.retrievalEndTime == WindowEnd);
		}

		// A message stored with a time stamp after the end retrieval time isn't released, and the retrieval goes on
		// until the on-board time passes its end
		storageAndRetrieval.storeTelemetry(telemetry, WindowEnd + StorageDelay);
		CHECK(ServiceTests::hasNoErrors());
		CHECK(ServiceTests::count() == PacketsInsideWindow);
		for (const auto& packetStoreId: RequestedPacketStoreIds) {
			REQUIRE(storageAndRetrieval.getPacketStore(packetStoreId).byTimeRangeRetrievalStatusEnabled);
		}

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("Time window that starts and ends at the same time") {
		constexpr uint64_t InstantTime = 7;
		constexpr uint64_t RetrievedPackets = 1;
		initializePacketStores();
		addTelemetryPacketsInPacketStores();
		const auto PacketStoreIds = validPacketStoreIds();
		const PacketStoreId& packetStoreId = PacketStoreIds[0];

		// ps2 holds one packet at the time of the window
		startByTimeRangeRetrieval(packetStoreId, Time::DefaultCUC(InstantTime), Time::DefaultCUC(InstantTime));

		CHECK(ServiceTests::hasNoErrors());
		CHECK(ServiceTests::count() == RetrievedPackets);
		uint64_t releasedMessage = 0;
		releasedMessage = checkReleasedPacketTimes(releasedMessage, packetStoreId, timestamps1,
		                                           Time::DefaultCUC(InstantTime), Time::DefaultCUC(InstantTime));
		CHECK(releasedMessage == RetrievedPackets);
		checkByTimeRangeRetrievalDisabled(packetStoreId);

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("Time window that ends before the next request") {
		constexpr auto WindowLength = std::chrono::seconds(10);
		constexpr auto DelayAfterWindow = std::chrono::seconds(1);
		initializePacketStores();
		const auto PacketStoreIds = validPacketStoreIds();
		const PacketStoreId& packetStoreId = PacketStoreIds[0];
		const auto& packetStore = storageAndRetrieval.getPacketStore(packetStoreId);

		const Time::DefaultCUC WindowStart = TimeGetter::getCurrentTimeDefaultCUC();
		startByTimeRangeRetrieval(packetStoreId, WindowStart, WindowStart + WindowLength);
		REQUIRE(packetStore.byTimeRangeRetrievalStatusEnabled);

		// Once the on-board time passes the end retrieval time, the next request ends the retrieval
		UTCTimestamp timeAfterWindow = ServiceTests::getMockTime();
		timeAfterWindow += WindowLength + DelayAfterWindow;
		ServiceTests::setMockTime(timeAfterWindow);
		Message statusRequest(StorageAndRetrievalService::ServiceType,
		                      StorageAndRetrievalService::MessageType::ReportStatusOfPacketStores, Message::TC,
		                      ApplicationId);
		MessageParser::execute(statusRequest);
		checkByTimeRangeRetrievalDisabled(packetStoreId);

		const Time::DefaultCUC NewWindowStart = TimeGetter::getCurrentTimeDefaultCUC();
		startByTimeRangeRetrieval(packetStoreId, NewWindowStart, NewWindowStart + WindowLength);

		CHECK(ServiceTests::hasNoErrors());
		REQUIRE(packetStore.byTimeRangeRetrievalStatusEnabled);
		REQUIRE(packetStore.retrievalStartTime == NewWindowStart);
		REQUIRE(packetStore.retrievalEndTime == NewWindowStart + WindowLength);

		// A TC[15,9] right after a window ends starts the next retrieval
		timeAfterWindow += WindowLength + DelayAfterWindow;
		ServiceTests::setMockTime(timeAfterWindow);
		const Time::DefaultCUC NextWindowStart = TimeGetter::getCurrentTimeDefaultCUC();
		startByTimeRangeRetrieval(packetStoreId, NextWindowStart, NextWindowStart + WindowLength);

		CHECK(ServiceTests::hasNoErrors());
		REQUIRE(packetStore.retrievalStartTime == NextWindowStart);

		ServiceTests::reset();
		Services.reset();
	}
}

TEST_CASE("Aborting the by-time-range retrieval of packet stores") {
	SECTION("Successful aborting of the by-time-range retrieval") {
		initializePacketStores();
		REQUIRE(storageAndRetrieval.currentNumberOfPacketStores() == 4);
		auto packetStoreIds = validPacketStoreIds();
		padWithZeros(packetStoreIds);

		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::AbortByTimeRangeRetrieval, Message::TC, 1);

		NumOfPacketStores numOfPacketStores = 3;
		request.appendUint16(numOfPacketStores);

		for (auto& packetStoreId: packetStoreIds) {
			storageAndRetrieval.getPacketStore(packetStoreId).openRetrievalStatus = PacketStore::Suspended;
			setByTimeRangeRetrievalStatus(storageAndRetrieval.getPacketStore(packetStoreId), true);
			request.appendString(packetStoreId);
		}

		MessageParser::execute(request);

		CHECK(ServiceTests::count() == 0);
		for (const auto& packetStoreId: etl::span(packetStoreIds).first(numOfPacketStores)) {
			checkByTimeRangeRetrievalDisabled(packetStoreId);
		}
		REQUIRE(storageAndRetrieval.getPacketStore(packetStoreIds[3]).byTimeRangeRetrievalStatusEnabled == true);

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("Failed aborting of the by-time-range retrieval") {
		initializePacketStores();
		REQUIRE(storageAndRetrieval.currentNumberOfPacketStores() == 4);
		auto wrongPacketStoreIds = invalidPacketStoreIds();
		auto correctPacketStoreIds = validPacketStoreIds();
		padWithZeros(correctPacketStoreIds);

		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::AbortByTimeRangeRetrieval, Message::TC, 1);

		NumOfPacketStores numOfPacketStores = 3;
		request.appendUint16(numOfPacketStores);

		for (auto& packetStoreId: correctPacketStoreIds) {
			setByTimeRangeRetrievalStatus(storageAndRetrieval.getPacketStore(packetStoreId), true);
		}

		for (const auto& packetStoreId: etl::span(wrongPacketStoreIds).first(numOfPacketStores)) {
			REQUIRE(not storageAndRetrieval.packetStoreExists(packetStoreId));
			request.appendString(packetStoreId);
		}

		MessageParser::execute(request);

		CHECK(ServiceTests::count() == 3);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::NonExistingPacketStore) == 3);
		for (auto& packetStoreId: correctPacketStoreIds) {
			REQUIRE(storageAndRetrieval.getPacketStore(packetStoreId).byTimeRangeRetrievalStatusEnabled);
		}

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("Successful abort of the by-time-range retrieval of all packet stores") {
		initializePacketStores();
		REQUIRE(storageAndRetrieval.currentNumberOfPacketStores() == 4);
		auto packetStoreIds = validPacketStoreIds();
		padWithZeros(packetStoreIds);

		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::AbortByTimeRangeRetrieval, Message::TC, 1);

		NumOfPacketStores numOfPacketStores = 0;
		request.appendUint16(numOfPacketStores);

		for (auto& packetStoreId: packetStoreIds) {
			setByTimeRangeRetrievalStatus(storageAndRetrieval.getPacketStore(packetStoreId), true);
		}

		MessageParser::execute(request);

		CHECK(ServiceTests::count() == 0);

		for (const auto& packetStoreId: packetStoreIds) {
			checkByTimeRangeRetrievalDisabled(packetStoreId);
		}

		ServiceTests::reset();
		Services.reset();
	}
}

TEST_CASE("Reporting the status of packet stores") {
	SECTION("Valid reporting of the packet store status") {
		initializePacketStores();
		REQUIRE(storageAndRetrieval.currentNumberOfPacketStores() == 4);
		auto packetStoreIds = validPacketStoreIds();
		padWithZeros(packetStoreIds);

		uint8_t packetStoreData[ECSSPacketStoreIdSize] = "ps2";
		uint8_t packetStoreData2[ECSSPacketStoreIdSize] = "ps25";
		uint8_t packetStoreData3[ECSSPacketStoreIdSize] = "ps799";
		uint8_t packetStoreData4[ECSSPacketStoreIdSize] = "ps5555";

		int count = 0;
		for (auto& packetStoreId: packetStoreIds) {
			auto& packetStore = storageAndRetrieval.getPacketStore(packetStoreId);
			packetStore.storageEnabled = (count % 2 == 0);
			setByTimeRangeRetrievalStatus(packetStore, count % 2 != 0);
			packetStore.openRetrievalStatus = (count % 2 == 0) ? PacketStore::InProgress : PacketStore::Suspended;
			count++;
		}

		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::ReportStatusOfPacketStores, Message::TC, 1);

		MessageParser::execute(request);

		CHECK(ServiceTests::count() == 1);
		Message report = ServiceTests::get(0);

		REQUIRE(report.messageType == StorageAndRetrievalService::MessageType::PacketStoresStatusReport);
		REQUIRE(report.readUint16() == 4);

		// Packet store 1
		uint8_t data[ECSSPacketStoreIdSize];
		report.readString(data, ECSSPacketStoreIdSize);
		CHECK(std::equal(std::begin(data), std::end(data), std::begin(packetStoreData)));
		CHECK(report.readBoolean() == true);
		CHECK(report.readEnum8() == 1);
		CHECK(report.readBoolean() == false);
		// Packet store 2
		report.readString(data, ECSSPacketStoreIdSize);
		CHECK(std::equal(std::begin(data), std::end(data), std::begin(packetStoreData2)));
		CHECK(report.readBoolean() == false);
		CHECK(report.readEnum8() == 0);
		CHECK(report.readBoolean() == true);
		// Packet store 3
		report.readString(data, ECSSPacketStoreIdSize);
		CHECK(std::equal(std::begin(data), std::end(data), std::begin(packetStoreData4)));
		CHECK(report.readBoolean() == false);
		CHECK(report.readEnum8() == 0);
		CHECK(report.readBoolean() == true);
		// Packet store 4
		report.readString(data, ECSSPacketStoreIdSize);
		CHECK(std::equal(std::begin(data), std::end(data), std::begin(packetStoreData3)));
		CHECK(report.readBoolean() == true);
		CHECK(report.readEnum8() == 1);
		CHECK(report.readBoolean() == false);

		ServiceTests::reset();
		Services.reset();
	}
}

TEST_CASE("Reporting the configuration of packet stores") {
	SECTION("Valid reporting of the configuration") {
		initializePacketStores();
		REQUIRE(storageAndRetrieval.currentNumberOfPacketStores() == 4);
		auto packetStoreIds = validPacketStoreIds();
		padWithZeros(packetStoreIds);

		uint8_t packetStoreData[ECSSPacketStoreIdSize] = "ps2";
		uint8_t packetStoreData2[ECSSPacketStoreIdSize] = "ps25";
		uint8_t packetStoreData3[ECSSPacketStoreIdSize] = "ps799";
		uint8_t packetStoreData4[ECSSPacketStoreIdSize] = "ps5555";

		int count = 0;
		for (auto& packetStoreId: packetStoreIds) {
			storageAndRetrieval.getPacketStore(packetStoreId).packetStoreType =
			    (count % 2 == 0) ? PacketStore::Circular : PacketStore::Bounded;
			count++;
		}

		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::ReportConfigurationOfPacketStores, Message::TC, 1);

		MessageParser::execute(request);

		CHECK(ServiceTests::count() == 1);
		Message report = ServiceTests::get(0);

		REQUIRE(report.messageType == StorageAndRetrievalService::MessageType::PacketStoreConfigurationReport);
		REQUIRE(report.readUint16() == 4);

		// Packet store 1
		uint8_t data[ECSSPacketStoreIdSize];
		report.readString(data, ECSSPacketStoreIdSize);
		CHECK(std::equal(std::begin(data), std::end(data), std::begin(packetStoreData)));
		CHECK(report.read<PacketStoreSize>() == 100);
		CHECK(report.read<PacketStoreType>() == 0);
		CHECK(report.read<VirtualChannel>() == 4);
		// Packet store 2
		report.readString(data, ECSSPacketStoreIdSize);
		CHECK(std::equal(std::begin(data), std::end(data), std::begin(packetStoreData2)));
		CHECK(report.read<PacketStoreSize>() == 200);
		CHECK(report.read<PacketStoreType>() == 1);
		CHECK(report.read<VirtualChannel>() == 6);
		// Packet store 3
		report.readString(data, ECSSPacketStoreIdSize);
		CHECK(std::equal(std::begin(data), std::end(data), std::begin(packetStoreData4)));
		CHECK(report.read<PacketStoreSize>() == 340);
		CHECK(report.read<PacketStoreType>() == 1);
		CHECK(report.read<VirtualChannel>() == 2);
		// Packet store 4
		report.readString(data, ECSSPacketStoreIdSize);
		CHECK(std::equal(std::begin(data), std::end(data), std::begin(packetStoreData3)));
		CHECK(report.read<PacketStoreSize>() == 550);
		CHECK(report.read<PacketStoreType>() == 0);
		CHECK(report.read<VirtualChannel>() == 1);

		ServiceTests::reset();
		Services.reset();
	}
}

TEST_CASE("Resizing the packet stores") {
	SECTION("Successful resizing of packet stores") {
		initializePacketStores();
		REQUIRE(storageAndRetrieval.currentNumberOfPacketStores() == 4);
		auto packetStoreIds = validPacketStoreIds();
		padWithZeros(packetStoreIds);

		PacketStoreSize newSizes[4] = {11, 22, 33, 44};

		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::ResizePacketStores, Message::TC, 1);

		NumOfPacketStores numOfPacketStores = 3;
		request.appendUint16(numOfPacketStores);
		int index = 0;
		for (auto& packetStoreId: packetStoreIds) {
			auto& packetStore = storageAndRetrieval.getPacketStore(packetStoreId);
			packetStore.storageEnabled = false;
			packetStore.openRetrievalStatus = PacketStore::Suspended;
			packetStore.byTimeRangeRetrievalStatusEnabled = false;

			request.appendString(packetStoreId);
			request.append<PacketStoreSize>(newSizes[index]);
			index++;
		}

		MessageParser::execute(request);

		CHECK(ServiceTests::count() == 0);
		for (int i = 0; i < numOfPacketStores; i++) {
			REQUIRE(storageAndRetrieval.getPacketStore(packetStoreIds[i]).sizeInBytes == newSizes[i]);
		}
		REQUIRE(storageAndRetrieval.getPacketStore(packetStoreIds[3]).sizeInBytes == 340);

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("Failed resizing of packet stores") {
		initializePacketStores();
		REQUIRE(storageAndRetrieval.currentNumberOfPacketStores() == 4);
		auto packetStoreIds = validPacketStoreIds();
		padWithZeros(packetStoreIds);

		PacketStoreSize oldSizes[4] = {100, 200, 550, 340};

		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::ResizePacketStores, Message::TC, 1);

		NumOfPacketStores numOfPacketStores = 4;
		request.appendUint16(numOfPacketStores);
		int index = 0;
		for (auto& packetStoreId: packetStoreIds) {
			auto& packetStore = storageAndRetrieval.getPacketStore(packetStoreId);
			packetStore.storageEnabled = (index % 2 == 0);
			setByTimeRangeRetrievalStatus(packetStore, index == 1);
			packetStore.openRetrievalStatus = (index == 3) ? PacketStore::InProgress : PacketStore::Suspended;

			request.appendString(packetStoreId);
			request.append<PacketStoreSize>(35);
			index++;
		}

		MessageParser::execute(request);

		CHECK(ServiceTests::count() == 4);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::GetPacketStoreWithStorageStatusEnabled) == 2);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::GetPacketStoreWithOpenRetrievalInProgress) == 1);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::GetPacketStoreWithByTimeRangeRetrieval) == 1);
		int i = 0;

		for (auto& packetStoreId: packetStoreIds) {
			REQUIRE(storageAndRetrieval.getPacketStore(packetStoreId).sizeInBytes == oldSizes[i++]);
		}

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("Memory unable to handle the requested size") {
		initializePacketStores();
		REQUIRE(storageAndRetrieval.currentNumberOfPacketStores() == 4);
		auto packetStoreIds = validPacketStoreIds();
		padWithZeros(packetStoreIds);

		PacketStoreSize newSizes[4] = {1000, 2000, 3400, 5500};

		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::ResizePacketStores, Message::TC, 1);

		NumOfPacketStores numOfPacketStores = 4;
		request.appendUint16(numOfPacketStores);
		int index = 0;
		for (auto& packetStoreId: packetStoreIds) {
			auto& packetStore = storageAndRetrieval.getPacketStore(packetStoreId);
			packetStore.storageEnabled = false;
			packetStore.byTimeRangeRetrievalStatusEnabled = false;
			packetStore.openRetrievalStatus = PacketStore::Suspended;

			request.appendString(packetStoreId);
			request.append<PacketStoreSize>(newSizes[index++]);
		}

		MessageParser::execute(request);

		CHECK(ServiceTests::count() == 4);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::UnableToHandlePacketStoreSize) == 4);

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("Request to resize non existing packet stores") {
		initializePacketStores();
		REQUIRE(storageAndRetrieval.currentNumberOfPacketStores() == 4);
		auto wrongPacketStoreIds = invalidPacketStoreIds();
		auto correctPacketStoreIds = validPacketStoreIds();
		padWithZeros(correctPacketStoreIds);

		PacketStoreSize oldSizes[4] = {100, 200, 550, 340};

		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::ResizePacketStores, Message::TC, 1);

		NumOfPacketStores numOfPacketStores = 4;
		request.appendUint16(numOfPacketStores);
		for (auto& packetStoreId: wrongPacketStoreIds) {
			request.appendString(packetStoreId);
			request.append<PacketStoreSize>(35);
		}

		MessageParser::execute(request);

		CHECK(ServiceTests::count() == 4);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::NonExistingPacketStore) == 4);
		int i = 0;
		for (auto& packetStoreId: correctPacketStoreIds) {
			REQUIRE(storageAndRetrieval.getPacketStore(packetStoreId).sizeInBytes == oldSizes[i++]);
		}

		ServiceTests::reset();
		Services.reset();
	}
}

TEST_CASE("Changing the packet store type to circular") {
	SECTION("Successful changing of type to circular") {
		initializePacketStores();
		REQUIRE(storageAndRetrieval.currentNumberOfPacketStores() == 4);
		auto packetStoreIds = validPacketStoreIds();
		padWithZeros(packetStoreIds);

		for (auto& packetStoreId: packetStoreIds) {
			auto& packetStore = storageAndRetrieval.getPacketStore(packetStoreId);
			packetStore.packetStoreType = PacketStore::Bounded;
			packetStore.storageEnabled = false;
			packetStore.byTimeRangeRetrievalStatusEnabled = false;
			packetStore.openRetrievalStatus = PacketStore::Suspended;
		}

		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::ChangeTypeToCircular, Message::TC, 1);

		request.appendString(packetStoreIds[0]);
		MessageParser::execute(request);

		CHECK(ServiceTests::count() == 0);
		REQUIRE(storageAndRetrieval.getPacketStore(packetStoreIds[0]).packetStoreType == PacketStore::Circular);
		REQUIRE(storageAndRetrieval.getPacketStore(packetStoreIds[1]).packetStoreType == PacketStore::Bounded);
		REQUIRE(storageAndRetrieval.getPacketStore(packetStoreIds[2]).packetStoreType == PacketStore::Bounded);
		REQUIRE(storageAndRetrieval.getPacketStore(packetStoreIds[3]).packetStoreType == PacketStore::Bounded);

		Message request2(StorageAndRetrievalService::ServiceType,
		                 StorageAndRetrievalService::MessageType::ChangeTypeToCircular, Message::TC, 1);

		request2.appendString(packetStoreIds[3]);
		MessageParser::execute(request2);

		CHECK(ServiceTests::count() == 0);
		REQUIRE(storageAndRetrieval.getPacketStore(packetStoreIds[0]).packetStoreType == PacketStore::Circular);
		REQUIRE(storageAndRetrieval.getPacketStore(packetStoreIds[1]).packetStoreType == PacketStore::Bounded);
		REQUIRE(storageAndRetrieval.getPacketStore(packetStoreIds[2]).packetStoreType == PacketStore::Bounded);
		REQUIRE(storageAndRetrieval.getPacketStore(packetStoreIds[3]).packetStoreType == PacketStore::Circular);

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("Failed changing of type to circular") {
		initializePacketStores();
		REQUIRE(storageAndRetrieval.currentNumberOfPacketStores() == 4);
		auto correctPacketStoreIds = validPacketStoreIds();
		auto wrongPacketStoreIds = invalidPacketStoreIds();
		padWithZeros(correctPacketStoreIds);

		int count = 0;
		for (auto& packetStoreId: correctPacketStoreIds) {
			auto& packetStore = storageAndRetrieval.getPacketStore(packetStoreId);
			packetStore.packetStoreType = PacketStore::Bounded;
			packetStore.storageEnabled = (count == 0);
			setByTimeRangeRetrievalStatus(packetStore, count == 1);
			packetStore.openRetrievalStatus = (count == 2) ? PacketStore::InProgress : PacketStore::Suspended;
			count++;
		}

		etl::array<PacketStoreId, 4> finalIds = {wrongPacketStoreIds[0], correctPacketStoreIds[0],
		                                         correctPacketStoreIds[1], correctPacketStoreIds[2]};

		etl::array<ErrorHandler::ExecutionStartErrorType, 4> expectedErrors = {
		    ErrorHandler::ExecutionStartErrorType::NonExistingPacketStore,
		    ErrorHandler::ExecutionStartErrorType::GetPacketStoreWithStorageStatusEnabled,
		    ErrorHandler::ExecutionStartErrorType::GetPacketStoreWithByTimeRangeRetrieval,
		    ErrorHandler::ExecutionStartErrorType::GetPacketStoreWithOpenRetrievalInProgress};

		for (int i = 0; i < 4; i++) {
			Message request(StorageAndRetrievalService::ServiceType,
			                StorageAndRetrievalService::MessageType::ChangeTypeToCircular, Message::TC, 1);

			request.appendString(finalIds[i]);
			MessageParser::execute(request);
			CHECK(ServiceTests::count() == static_cast<uint64_t>(i + 1));
			CHECK(ServiceTests::countThrownErrors(expectedErrors[i]) == 1);
		}

		REQUIRE(storageAndRetrieval.getPacketStore(correctPacketStoreIds[0]).packetStoreType == PacketStore::Bounded);
		REQUIRE(storageAndRetrieval.getPacketStore(correctPacketStoreIds[1]).packetStoreType == PacketStore::Bounded);
		REQUIRE(storageAndRetrieval.getPacketStore(correctPacketStoreIds[2]).packetStoreType == PacketStore::Bounded);
		REQUIRE(storageAndRetrieval.getPacketStore(correctPacketStoreIds[3]).packetStoreType == PacketStore::Bounded);

		ServiceTests::reset();
		Services.reset();
	}
}

TEST_CASE("Changing the packet store type to bounded") {
	SECTION("Successful changing of type to bounded") {
		initializePacketStores();
		REQUIRE(storageAndRetrieval.currentNumberOfPacketStores() == 4);
		auto packetStoreIds = validPacketStoreIds();
		padWithZeros(packetStoreIds);

		for (auto& packetStoreId: packetStoreIds) {
			storageAndRetrieval.getPacketStore(packetStoreId).packetStoreType = PacketStore::Circular;
			storageAndRetrieval.getPacketStore(packetStoreId).storageEnabled = false;
			storageAndRetrieval.getPacketStore(packetStoreId).byTimeRangeRetrievalStatusEnabled = false;
			storageAndRetrieval.getPacketStore(packetStoreId).openRetrievalStatus = PacketStore::Suspended;
		}

		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::ChangeTypeToBounded, Message::TC, 1);

		request.appendString(packetStoreIds[0]);
		MessageParser::execute(request);

		CHECK(ServiceTests::count() == 0);
		REQUIRE(storageAndRetrieval.getPacketStore(packetStoreIds[0]).packetStoreType == PacketStore::Bounded);
		REQUIRE(storageAndRetrieval.getPacketStore(packetStoreIds[1]).packetStoreType == PacketStore::Circular);
		REQUIRE(storageAndRetrieval.getPacketStore(packetStoreIds[2]).packetStoreType == PacketStore::Circular);
		REQUIRE(storageAndRetrieval.getPacketStore(packetStoreIds[3]).packetStoreType == PacketStore::Circular);

		Message request2(StorageAndRetrievalService::ServiceType,
		                 StorageAndRetrievalService::MessageType::ChangeTypeToBounded, Message::TC, 1);

		request2.appendString(packetStoreIds[3]);
		MessageParser::execute(request2);

		CHECK(ServiceTests::count() == 0);
		REQUIRE(storageAndRetrieval.getPacketStore(packetStoreIds[0]).packetStoreType == PacketStore::Bounded);
		REQUIRE(storageAndRetrieval.getPacketStore(packetStoreIds[1]).packetStoreType == PacketStore::Circular);
		REQUIRE(storageAndRetrieval.getPacketStore(packetStoreIds[2]).packetStoreType == PacketStore::Circular);
		REQUIRE(storageAndRetrieval.getPacketStore(packetStoreIds[3]).packetStoreType == PacketStore::Bounded);

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("Failed changing of type to bounded") {
		initializePacketStores();
		REQUIRE(storageAndRetrieval.currentNumberOfPacketStores() == 4);
		auto correctPacketStoreIds = validPacketStoreIds();
		auto wrongPacketStoreIds = invalidPacketStoreIds();
		padWithZeros(correctPacketStoreIds);

		int count = 0;
		for (auto& packetStoreId: correctPacketStoreIds) {
			storageAndRetrieval.getPacketStore(packetStoreId).packetStoreType = PacketStore::Circular;
			storageAndRetrieval.getPacketStore(packetStoreId).storageEnabled = (count == 0);
			setByTimeRangeRetrievalStatus(storageAndRetrieval.getPacketStore(packetStoreId), count == 1);
			storageAndRetrieval.getPacketStore(packetStoreId).openRetrievalStatus =
			    (count == 2) ? PacketStore::InProgress : PacketStore::Suspended;
			count++;
		}

		etl::array<PacketStoreId, 4> finalIds = {wrongPacketStoreIds[0], correctPacketStoreIds[0],
		                                         correctPacketStoreIds[1], correctPacketStoreIds[2]};

		etl::array<ErrorHandler::ExecutionStartErrorType, 4> expectedErrors = {
		    ErrorHandler::ExecutionStartErrorType::NonExistingPacketStore,
		    ErrorHandler::ExecutionStartErrorType::GetPacketStoreWithStorageStatusEnabled,
		    ErrorHandler::ExecutionStartErrorType::GetPacketStoreWithByTimeRangeRetrieval,
		    ErrorHandler::ExecutionStartErrorType::GetPacketStoreWithOpenRetrievalInProgress};

		for (int i = 0; i < 4; i++) {
			Message request(StorageAndRetrievalService::ServiceType,
			                StorageAndRetrievalService::MessageType::ChangeTypeToBounded, Message::TC, 1);

			request.appendString(finalIds[i]);
			MessageParser::execute(request);
			CHECK(ServiceTests::count() == static_cast<uint64_t>(i + 1));
			CHECK(ServiceTests::countThrownErrors(expectedErrors[i]) == 1);
		}

		REQUIRE(storageAndRetrieval.getPacketStore(correctPacketStoreIds[0]).packetStoreType == PacketStore::Circular);
		REQUIRE(storageAndRetrieval.getPacketStore(correctPacketStoreIds[1]).packetStoreType == PacketStore::Circular);
		REQUIRE(storageAndRetrieval.getPacketStore(correctPacketStoreIds[2]).packetStoreType == PacketStore::Circular);
		REQUIRE(storageAndRetrieval.getPacketStore(correctPacketStoreIds[3]).packetStoreType == PacketStore::Circular);

		ServiceTests::reset();
		Services.reset();
	}
}

TEST_CASE("Changing the virtual channel of packet stores") {
	SECTION("Successful change of virtual channel") {
		initializePacketStores();
		REQUIRE(storageAndRetrieval.currentNumberOfPacketStores() == 4);
		auto packetStoreIds = validPacketStoreIds();
		padWithZeros(packetStoreIds);

		uint8_t virtualChannels[2] = {1, 5};

		for (auto& packetStoreId: packetStoreIds) {
			storageAndRetrieval.getPacketStore(packetStoreId).byTimeRangeRetrievalStatusEnabled = false;
			storageAndRetrieval.getPacketStore(packetStoreId).openRetrievalStatus = PacketStore::Suspended;
		}

		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::ChangeVirtualChannel, Message::TC, 1);

		request.appendString(packetStoreIds[0]);
		request.append<VirtualChannel>(virtualChannels[0]);

		MessageParser::execute(request);

		CHECK(ServiceTests::count() == 0);
		REQUIRE(storageAndRetrieval.getPacketStore(packetStoreIds[0]).virtualChannel == virtualChannels[0]);
		REQUIRE(storageAndRetrieval.getPacketStore(packetStoreIds[1]).virtualChannel == 6);
		REQUIRE(storageAndRetrieval.getPacketStore(packetStoreIds[2]).virtualChannel == 1);
		REQUIRE(storageAndRetrieval.getPacketStore(packetStoreIds[3]).virtualChannel == 2);

		Message request2(StorageAndRetrievalService::ServiceType,
		                 StorageAndRetrievalService::MessageType::ChangeVirtualChannel, Message::TC, 1);

		request2.appendString(packetStoreIds[3]);
		request2.append<VirtualChannel>(virtualChannels[1]);

		MessageParser::execute(request2);

		CHECK(ServiceTests::count() == 0);
		REQUIRE(storageAndRetrieval.getPacketStore(packetStoreIds[0]).virtualChannel == virtualChannels[0]);
		REQUIRE(storageAndRetrieval.getPacketStore(packetStoreIds[1]).virtualChannel == 6);
		REQUIRE(storageAndRetrieval.getPacketStore(packetStoreIds[2]).virtualChannel == 1);
		REQUIRE(storageAndRetrieval.getPacketStore(packetStoreIds[3]).virtualChannel == virtualChannels[1]);

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("Failed change of virtual channel") {
		initializePacketStores();
		REQUIRE(storageAndRetrieval.currentNumberOfPacketStores() == 4);
		auto correctPacketStoreIds = validPacketStoreIds();
		auto wrongPacketStoreIds = invalidPacketStoreIds();
		padWithZeros(correctPacketStoreIds);

		VirtualChannel oldVirtualChannels[4] = {4, 6, 1, 2};

		int count = 0;
		for (auto& packetStoreId: correctPacketStoreIds) {
			setByTimeRangeRetrievalStatus(storageAndRetrieval.getPacketStore(packetStoreId), count == 0);
			storageAndRetrieval.getPacketStore(packetStoreId).openRetrievalStatus =
			    (count == 1) ? PacketStore::InProgress : PacketStore::Suspended;
			count++;
		}

		etl::array<PacketStoreId, 4> finalIds = {wrongPacketStoreIds[0], correctPacketStoreIds[0],
		                                         correctPacketStoreIds[1], correctPacketStoreIds[2]};

		etl::array<ErrorHandler::ExecutionStartErrorType, 4> expectedErrors = {
		    ErrorHandler::ExecutionStartErrorType::NonExistingPacketStore,
		    ErrorHandler::ExecutionStartErrorType::GetPacketStoreWithByTimeRangeRetrieval,
		    ErrorHandler::ExecutionStartErrorType::GetPacketStoreWithOpenRetrievalInProgress,
		    ErrorHandler::ExecutionStartErrorType::InvalidVirtualChannel};

		for (int i = 0; i < 4; i++) {
			Message request(StorageAndRetrievalService::ServiceType,
			                StorageAndRetrievalService::MessageType::ChangeVirtualChannel, Message::TC, 1);

			request.appendString(finalIds[i]);
			request.appendUint8(i == 3 ? VirtualChannelLimits.max + 1 : 3);
			MessageParser::execute(request);
			CHECK(ServiceTests::count() == static_cast<uint64_t>(i + 1));
			CHECK(ServiceTests::countThrownErrors(expectedErrors[i]) == 1);
		}

		int index = 0;
		for (auto& packetStoreId: correctPacketStoreIds) {
			REQUIRE(storageAndRetrieval.getPacketStore(packetStoreId).virtualChannel == oldVirtualChannels[index]);
			index++;
		}

		ServiceTests::reset();
		Services.reset();
	}
}

TEST_CASE("Reporting the content summary of packet stores") {
	SECTION("Successful content summary report of specified packet stores") {
		initializePacketStores();
		addTelemetryPacketsInPacketStores();

		REQUIRE(storageAndRetrieval.currentNumberOfPacketStores() == 4);
		auto packetStoreIds = validPacketStoreIds();
		padWithZeros(packetStoreIds);

		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::ReportContentSummaryOfPacketStores, Message::TC, 1);

		NumOfPacketStores numOfPacketStores = 2;
		request.appendUint16(numOfPacketStores);
		for (int i = 0; i < numOfPacketStores; i++) {
			storageAndRetrieval.getPacketStore(packetStoreIds[i]).openRetrievalStartTimeTag = Time::DefaultCUC(5);
			request.appendString(packetStoreIds[i]);
		}

		uint8_t packetStoreData[ECSSPacketStoreIdSize] = "ps2";
		uint8_t packetStoreData2[ECSSPacketStoreIdSize] = "ps25";

		MessageParser::execute(request);

		CHECK(ServiceTests::count() == 1);
		Message report = ServiceTests::get(0);
		REQUIRE(report.messageType == StorageAndRetrievalService::MessageType::PacketStoreContentSummaryReport);
		REQUIRE(report.readUint16() == 2);

		// Packet store 1
		uint8_t data[ECSSPacketStoreIdSize];
		report.readString(data, ECSSPacketStoreIdSize);
		CHECK(std::equal(std::begin(packetStoreData), std::end(packetStoreData), std::begin(data)));
		CHECK(report.read<Time::DefaultCUC>() == timestamps1[0]);
		CHECK(report.read<Time::DefaultCUC>() == timestamps1[5]);
		CHECK(report.readUint32() == Time::DefaultCUC(5).formatAsBytes());
		CHECK(report.read<PercentageFilled>() == 60);
		CHECK(report.read<PercentageFilled>() == 40);
		// Packet store 2
		report.readString(data, ECSSPacketStoreIdSize);
		CHECK(std::equal(std::begin(packetStoreData2), std::end(packetStoreData2), std::begin(data)));
		CHECK(report.read<Time::DefaultCUC>() == timestamps2[0]);
		CHECK(report.read<Time::DefaultCUC>() == timestamps2[4]);
		CHECK(report.readUint32() == Time::DefaultCUC(5).formatAsBytes());
		CHECK(report.read<PercentageFilled>() == 50);
		CHECK(report.read<PercentageFilled>() == 20);

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("Packets released at the open retrieval start time tag are not left to transfer") {
		constexpr uint64_t PacketTime = 30;
		constexpr uint64_t ReleasedPackets = 2;
		constexpr uint64_t PendingPackets = 1;
		constexpr NumOfPacketStores ReportedPacketStores = 1;
		constexpr uint16_t FullPercentage = 100;
		initializePacketStores();
		const auto PacketStoreIds = validPacketStoreIds();
		const PacketStoreId& packetStoreId = PacketStoreIds[0];
		Message telemetry(StorageAndRetrievalService::ServiceType,
		                  StorageAndRetrievalService::MessageType::PacketStoreConfigurationReport, Message::TM,
		                  ApplicationId);
		selectReportInPacketStore(telemetry, packetStoreId);

		storageAndRetrieval.getPacketStore(packetStoreId).openRetrievalStatus = PacketStore::InProgress;
		storeTelemetryPackets(telemetry, Time::DefaultCUC(PacketTime), ReleasedPackets);
		executeForPacketStore(StorageAndRetrievalService::MessageType::SuspendOpenRetrievalOfPacketStores, packetStoreId);
		storeTelemetryPackets(telemetry, Time::DefaultCUC(PacketTime), PendingPackets);
		executeForPacketStore(StorageAndRetrievalService::MessageType::ReportContentSummaryOfPacketStores, packetStoreId);

		CHECK(ServiceTests::hasNoErrors());
		REQUIRE(ServiceTests::count() == ReleasedPackets + ReportedPacketStores);
		CHECK_FALSE(ServiceTests::getVirtualChannel(ReleasedPackets).has_value());
		Message report = ServiceTests::get(ReleasedPackets);
		REQUIRE(report.messageType == StorageAndRetrievalService::MessageType::PacketStoreContentSummaryReport);
		REQUIRE(report.readUint16() == ReportedPacketStores);
		report.skipBytes(ECSSPacketStoreIdSize);
		CHECK(report.read<Time::DefaultCUC>() == Time::DefaultCUC(PacketTime));
		CHECK(report.read<Time::DefaultCUC>() == Time::DefaultCUC(PacketTime));
		CHECK(report.read<Time::DefaultCUC>() == Time::DefaultCUC(PacketTime));
		CHECK(report.read<PercentageFilled>() == (ReleasedPackets + PendingPackets) * FullPercentage / ECSSMaxPacketStoreSize);
		CHECK(report.read<PercentageFilled>() == PendingPackets * FullPercentage / ECSSMaxPacketStoreSize);

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("Successful content summary report of all packet stores") {
		initializePacketStores();
		addTelemetryPacketsInPacketStores();

		REQUIRE(storageAndRetrieval.currentNumberOfPacketStores() == 4);
		auto packetStoreIds = validPacketStoreIds();
		padWithZeros(packetStoreIds);

		int count = 0;
		for (auto& packetStoreId: packetStoreIds) {
			storageAndRetrieval.getPacketStore(packetStoreId).openRetrievalStartTimeTag = Time::DefaultCUC((count == 3) ? 20 : 15);
			count++;
		}

		uint8_t packetStoreData[ECSSPacketStoreIdSize] = "ps2";
		uint8_t packetStoreData2[ECSSPacketStoreIdSize] = "ps25";
		uint8_t packetStoreData3[ECSSPacketStoreIdSize] = "ps5555";
		uint8_t packetStoreData4[ECSSPacketStoreIdSize] = "ps799";

		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::ReportContentSummaryOfPacketStores, Message::TC, 1);

		NumOfPacketStores numOfPacketStores = 0;
		request.appendUint16(numOfPacketStores);

		MessageParser::execute(request);

		CHECK(ServiceTests::count() == 1);
		Message report = ServiceTests::get(0);
		REQUIRE(report.messageType == StorageAndRetrievalService::MessageType::PacketStoreContentSummaryReport);
		REQUIRE(report.readUint16() == 4);

		// Packet store 1
		uint8_t data[ECSSPacketStoreIdSize];
		report.readString(data, ECSSPacketStoreIdSize);
		CHECK(std::equal(std::begin(packetStoreData), std::end(packetStoreData), std::begin(data)));
		CHECK(report.read<Time::DefaultCUC>() == timestamps1[0]);
		CHECK(report.read<Time::DefaultCUC>() == timestamps1[5]);
		CHECK(report.readUint32() == Time::DefaultCUC(15).formatAsBytes());
		CHECK(report.read<PercentageFilled>() == 60);
		CHECK(report.read<PercentageFilled>() == 0);
		// Packet store 2
		report.readString(data, ECSSPacketStoreIdSize);
		CHECK(std::equal(std::begin(packetStoreData2), std::end(packetStoreData2), std::begin(data)));
		CHECK(report.read<Time::DefaultCUC>() == timestamps2[0]);
		CHECK(report.read<Time::DefaultCUC>() == timestamps2[4]);
		CHECK(report.readUint32() == Time::DefaultCUC(15).formatAsBytes());
		CHECK(report.read<PercentageFilled>() == 50);
		CHECK(report.read<PercentageFilled>() == 20);
		// Packet store 3
		report.readString(data, ECSSPacketStoreIdSize);
		CHECK(std::equal(std::begin(packetStoreData3), std::end(packetStoreData3), std::begin(data)));
		CHECK(report.read<Time::DefaultCUC>() == timestamps4[0]);
		CHECK(report.read<Time::DefaultCUC>() == timestamps4[7]);
		CHECK(report.readUint32() == Time::DefaultCUC(20).formatAsBytes());
		CHECK(report.read<PercentageFilled>() == 80);
		CHECK(report.read<PercentageFilled>() == 60);
		// Packet store 4
		report.readString(data, ECSSPacketStoreIdSize);
		CHECK(std::equal(std::begin(packetStoreData4), std::end(packetStoreData4), std::begin(data)));
		CHECK(report.read<Time::DefaultCUC>() == timestamps3[0]);
		CHECK(report.read<Time::DefaultCUC>() == timestamps3[3]);
		CHECK(report.readUint32() == Time::DefaultCUC(15).formatAsBytes());
		CHECK(report.read<PercentageFilled>() == 40);
		CHECK(report.read<PercentageFilled>() == 0);

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("Failed content summary report of packet stores") {
		initializePacketStores();
		addTelemetryPacketsInPacketStores();

		REQUIRE(storageAndRetrieval.currentNumberOfPacketStores() == 4);
		auto correctPacketStoreIds = validPacketStoreIds();
		auto wrongPacketStoreIds = invalidPacketStoreIds();
		padWithZeros(correctPacketStoreIds);

		etl::array<PacketStoreId, 3> finalIds = {wrongPacketStoreIds[0], wrongPacketStoreIds[1],
		                                         correctPacketStoreIds[0]};

		storageAndRetrieval.getPacketStore(correctPacketStoreIds[0]).openRetrievalStartTimeTag = Time::DefaultCUC(5);

		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::ReportContentSummaryOfPacketStores, Message::TC, 1);

		NumOfPacketStores numOfPacketStores = 3;
		request.appendUint16(numOfPacketStores);
		for (int i = 0; i < numOfPacketStores; i++) {
			request.appendString(finalIds[i]);
		}

		uint8_t packetStoreData[ECSSPacketStoreIdSize] = "ps2";

		MessageParser::execute(request);

		CHECK(ServiceTests::count() == 3);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::NonExistingPacketStore) == 2);

		Message report = ServiceTests::get(2);
		REQUIRE(report.messageType == StorageAndRetrievalService::MessageType::PacketStoreContentSummaryReport);
		REQUIRE(report.readUint16() == 1);

		// Packet store 1
		uint8_t data[ECSSPacketStoreIdSize];
		report.readString(data, ECSSPacketStoreIdSize);
		CHECK(std::equal(std::begin(packetStoreData), std::end(packetStoreData), std::begin(data)));
		CHECK(report.readUint32() == timestamps1[0].formatAsBytes());
		CHECK(report.readUint32() == timestamps1[5].formatAsBytes());
		CHECK(report.readUint32() == Time::DefaultCUC(5).formatAsBytes());
		CHECK(report.read<PercentageFilled>() == 60);
		CHECK(report.read<PercentageFilled>() == 40);

		ServiceTests::reset();
		Services.reset();
	}
}

TEST_CASE("Deleting packet store content") {
	SECTION("Successful deletion of content, specified time-tag in the middle of the packets stored") {
		initializePacketStores();
		addTelemetryPacketsInPacketStores();

		REQUIRE(storageAndRetrieval.currentNumberOfPacketStores() == 4);
		auto packetStoreIds = validPacketStoreIds();
		padWithZeros(packetStoreIds);

		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::DeletePacketStoreContent, Message::TC, 1);

		Time::DefaultCUC storageTime(5);
		NumOfPacketStores numOfPacketStores = 2;
		request.append<Time::DefaultCUC>(storageTime);
		request.appendUint16(numOfPacketStores);

		for (int i = 0; i < numOfPacketStores; i++) {
			auto packetStoreId = packetStoreIds[i];
			storageAndRetrieval.getPacketStore(packetStoreId).openRetrievalStatus = PacketStore::Suspended;
			storageAndRetrieval.getPacketStore(packetStoreId).byTimeRangeRetrievalStatusEnabled = false;
			request.appendString(packetStoreId);
		}
		REQUIRE(storageAndRetrieval.getPacketStore(packetStoreIds[0]).storedTelemetryPackets.size() == 6);
		REQUIRE(storageAndRetrieval.getPacketStore(packetStoreIds[1]).storedTelemetryPackets.size() == 5);

		MessageParser::execute(request);
		CHECK(ServiceTests::count() == 0);

		Time::DefaultCUC expectedTimeStamps1[3] = {Time::DefaultCUC(7), Time::DefaultCUC(9), Time::DefaultCUC(11)};
		Time::DefaultCUC expectedTimeStamps2[2] = {Time::DefaultCUC(15), Time::DefaultCUC(22)};
		Time::DefaultCUC leftTimeStamps1[3];
		Time::DefaultCUC leftTimeStamps2[2];

		int count = 0;
		for (auto& tmPacket: storageAndRetrieval.getPacketStore(packetStoreIds[0]).storedTelemetryPackets) {
			leftTimeStamps1[count++] = tmPacket.first;
		}
		count = 0;
		for (auto& tmPacket: storageAndRetrieval.getPacketStore(packetStoreIds[1]).storedTelemetryPackets) {
			leftTimeStamps2[count++] = tmPacket.first;
		}
		REQUIRE(storageAndRetrieval.getPacketStore(packetStoreIds[0]).storedTelemetryPackets.size() == 3);
		REQUIRE(storageAndRetrieval.getPacketStore(packetStoreIds[1]).storedTelemetryPackets.size() == 2);
		REQUIRE(
		    std::equal(std::begin(expectedTimeStamps1), std::end(expectedTimeStamps1), std::begin(leftTimeStamps1)));
		REQUIRE(
		    std::equal(std::begin(expectedTimeStamps2), std::end(expectedTimeStamps2), std::begin(leftTimeStamps2)));

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("Successful deletion of content, specified time-tag is smaller than the min stored timestamp") {
		initializePacketStores();
		addTelemetryPacketsInPacketStores();

		REQUIRE(storageAndRetrieval.currentNumberOfPacketStores() == 4);
		auto packetStoreIds = validPacketStoreIds();
		padWithZeros(packetStoreIds);

		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::DeletePacketStoreContent, Message::TC, 1);

		Time::DefaultCUC storageTime(3);
		NumOfPacketStores numOfPacketStores = 2;
		request.append<Time::DefaultCUC>(storageTime);
		request.appendUint16(numOfPacketStores);

		for (int i = 2; i < numOfPacketStores + 2; i++) {
			auto packetStoreId = packetStoreIds[i];
			storageAndRetrieval.getPacketStore(packetStoreId).openRetrievalStatus = PacketStore::Suspended;
			storageAndRetrieval.getPacketStore(packetStoreId).byTimeRangeRetrievalStatusEnabled = false;
			request.appendString(packetStoreId);
		}
		REQUIRE(storageAndRetrieval.getPacketStore(packetStoreIds[2]).storedTelemetryPackets.size() == 4);
		REQUIRE(storageAndRetrieval.getPacketStore(packetStoreIds[3]).storedTelemetryPackets.size() == 8);

		MessageParser::execute(request);
		CHECK(ServiceTests::count() == 0);

		Time::DefaultCUC expectedTimeStamps1[4] = {Time::DefaultCUC(4), Time::DefaultCUC(7), Time::DefaultCUC(9), Time::DefaultCUC(14)};
		Time::DefaultCUC expectedTimeStamps2[8] = {Time::DefaultCUC(4), Time::DefaultCUC(6), Time::DefaultCUC(34), Time::DefaultCUC(40),
		                                           Time::DefaultCUC(44),
		                                           Time::DefaultCUC(51), Time::DefaultCUC(52), Time::DefaultCUC(58)};
		Time::DefaultCUC leftTimeStamps1[4];
		Time::DefaultCUC leftTimeStamps2[8];

		int count = 0;
		for (auto& tmPacket: storageAndRetrieval.getPacketStore(packetStoreIds[2]).storedTelemetryPackets) {
			leftTimeStamps1[count++] = tmPacket.first;
		}
		count = 0;
		for (auto& tmPacket: storageAndRetrieval.getPacketStore(packetStoreIds[3]).storedTelemetryPackets) {
			leftTimeStamps2[count++] = tmPacket.first;
		}
		REQUIRE(storageAndRetrieval.getPacketStore(packetStoreIds[2]).storedTelemetryPackets.size() == 4);
		REQUIRE(storageAndRetrieval.getPacketStore(packetStoreIds[3]).storedTelemetryPackets.size() == 8);
		REQUIRE(
		    std::equal(std::begin(expectedTimeStamps1), std::end(expectedTimeStamps1), std::begin(leftTimeStamps1)));
		REQUIRE(
		    std::equal(std::begin(expectedTimeStamps2), std::end(expectedTimeStamps2), std::begin(leftTimeStamps2)));

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("Successful deletion of content, specified time-tag is larger than the max stored timestamp") {
		initializePacketStores();
		addTelemetryPacketsInPacketStores();

		REQUIRE(storageAndRetrieval.currentNumberOfPacketStores() == 4);
		auto packetStoreIds = validPacketStoreIds();
		padWithZeros(packetStoreIds);

		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::DeletePacketStoreContent, Message::TC, 1);

		Time::DefaultCUC storageTime(59);
		NumOfPacketStores numOfPacketStores = 2;
		request.append<Time::DefaultCUC>(storageTime);
		request.appendUint16(numOfPacketStores);

		for (int i = 2; i < numOfPacketStores + 2; i++) {
			auto packetStoreId = packetStoreIds[i];
			storageAndRetrieval.getPacketStore(packetStoreId).openRetrievalStatus = PacketStore::Suspended;
			storageAndRetrieval.getPacketStore(packetStoreId).byTimeRangeRetrievalStatusEnabled = false;
			request.appendString(packetStoreId);
		}
		REQUIRE(storageAndRetrieval.getPacketStore(packetStoreIds[2]).storedTelemetryPackets.size() == 4);
		REQUIRE(storageAndRetrieval.getPacketStore(packetStoreIds[3]).storedTelemetryPackets.size() == 8);

		MessageParser::execute(request);
		CHECK(ServiceTests::count() == 0);

		REQUIRE(storageAndRetrieval.getPacketStore(packetStoreIds[2]).storedTelemetryPackets.empty());
		REQUIRE(storageAndRetrieval.getPacketStore(packetStoreIds[3]).storedTelemetryPackets.empty());

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("Deletion of content for all packet stores, some with retrievals in progress") {
		initializePacketStores();
		addTelemetryPacketsInPacketStores();

		REQUIRE(storageAndRetrieval.currentNumberOfPacketStores() == 4);
		auto packetStoreIds = validPacketStoreIds();
		padWithZeros(packetStoreIds);

		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::DeletePacketStoreContent, Message::TC, 1);

		Time::DefaultCUC storageTime(15);
		NumOfPacketStores numOfPacketStores = 0;
		request.append<Time::DefaultCUC>(storageTime);
		request.appendUint16(numOfPacketStores);

		int count = 0;
		for (auto& packetStoreId: packetStoreIds) {
			setByTimeRangeRetrievalStatus(storageAndRetrieval.getPacketStore(packetStoreId), count == 0);
			storageAndRetrieval.getPacketStore(packetStoreId).openRetrievalStatus =
			    (count == 1) ? PacketStore::InProgress : PacketStore::Suspended;
			count++;
		}
		REQUIRE(storageAndRetrieval.getPacketStore(packetStoreIds[0]).storedTelemetryPackets.size() == 6);
		REQUIRE(storageAndRetrieval.getPacketStore(packetStoreIds[1]).storedTelemetryPackets.size() == 5);
		REQUIRE(storageAndRetrieval.getPacketStore(packetStoreIds[2]).storedTelemetryPackets.size() == 4);
		REQUIRE(storageAndRetrieval.getPacketStore(packetStoreIds[3]).storedTelemetryPackets.size() == 8);

		MessageParser::execute(request);

		// Requirement 6.15.3.7.1h: the instruction for all packet stores deletes the content of each one, whatever its
		// retrievals, without a failure report
		CHECK(ServiceTests::hasNoErrors());
		CHECK(ServiceTests::count() == 0);

		REQUIRE(storageAndRetrieval.getPacketStore(packetStoreIds[0]).storedTelemetryPackets.empty());
		REQUIRE(storageAndRetrieval.getPacketStore(packetStoreIds[1]).storedTelemetryPackets.size() == 1);
		REQUIRE(storageAndRetrieval.getPacketStore(packetStoreIds[2]).storedTelemetryPackets.empty());
		REQUIRE(storageAndRetrieval.getPacketStore(packetStoreIds[3]).storedTelemetryPackets.size() == 6);

		Time::DefaultCUC expectedTimeStamps2[1] = {Time::DefaultCUC(22)};
		Time::DefaultCUC expectedTimeStamps4[6] = {Time::DefaultCUC(34), Time::DefaultCUC(40), Time::DefaultCUC(44), Time::DefaultCUC(51),
		                                           Time::DefaultCUC(52), Time::DefaultCUC(58)};

		Time::DefaultCUC leftTimeStamps2[1];
		Time::DefaultCUC leftTimeStamps4[6];

		count = 0;
		for (auto& tmPacket: storageAndRetrieval.getPacketStore(packetStoreIds[1]).storedTelemetryPackets) {
			leftTimeStamps2[count++] = tmPacket.first;
		}
		count = 0;
		for (auto& tmPacket: storageAndRetrieval.getPacketStore(packetStoreIds[3]).storedTelemetryPackets) {
			leftTimeStamps4[count++] = tmPacket.first;
		}

		REQUIRE(
		    std::equal(std::begin(expectedTimeStamps2), std::end(expectedTimeStamps2), std::begin(leftTimeStamps2)));
		REQUIRE(
		    std::equal(std::begin(expectedTimeStamps4), std::end(expectedTimeStamps4), std::begin(leftTimeStamps4)));

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("Failed deletion of content") {
		initializePacketStores();
		addTelemetryPacketsInPacketStores();

		REQUIRE(storageAndRetrieval.currentNumberOfPacketStores() == 4);
		auto correctPacketStoreIds = validPacketStoreIds();
		auto wrongPacketStoreIds = invalidPacketStoreIds();
		padWithZeros(correctPacketStoreIds);

		etl::array<PacketStoreId, 7> finalIds = {
		    wrongPacketStoreIds[0], wrongPacketStoreIds[1], wrongPacketStoreIds[2], correctPacketStoreIds[0],
		    correctPacketStoreIds[1], correctPacketStoreIds[2], correctPacketStoreIds[3]};

		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::DeletePacketStoreContent, Message::TC, 1);

		Time::DefaultCUC storageTime(59);
		NumOfPacketStores numOfPacketStores = 7;
		request.append<Time::DefaultCUC>(storageTime);
		request.appendUint16(numOfPacketStores);

		for (int i = 0; i < 3; i++) {
			auto packetStoreId = finalIds[i];
			request.appendString(packetStoreId);
		}

		for (int i = 3; i < 7; i++) {
			auto packetStoreId = finalIds[i];
			setByTimeRangeRetrievalStatus(storageAndRetrieval.getPacketStore(packetStoreId), i == 4 || i == 6);
			storageAndRetrieval.getPacketStore(packetStoreId).openRetrievalStatus =
			    (i == 3 || i == 5) ? PacketStore::InProgress : PacketStore::Suspended;
			request.appendString(packetStoreId);
		}

		REQUIRE(storageAndRetrieval.getPacketStore(correctPacketStoreIds[0]).storedTelemetryPackets.size() == 6);
		REQUIRE(storageAndRetrieval.getPacketStore(correctPacketStoreIds[1]).storedTelemetryPackets.size() == 5);
		REQUIRE(storageAndRetrieval.getPacketStore(correctPacketStoreIds[2]).storedTelemetryPackets.size() == 4);
		REQUIRE(storageAndRetrieval.getPacketStore(correctPacketStoreIds[3]).storedTelemetryPackets.size() == 8);

		MessageParser::execute(request);

		CHECK(ServiceTests::count() == 7);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::NonExistingPacketStore) == 3);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::SetPacketStoreWithByTimeRangeRetrieval) == 2);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::SetPacketStoreWithOpenRetrievalInProgress) == 2);

		REQUIRE(storageAndRetrieval.getPacketStore(correctPacketStoreIds[0]).storedTelemetryPackets.size() == 6);
		REQUIRE(storageAndRetrieval.getPacketStore(correctPacketStoreIds[1]).storedTelemetryPackets.size() == 5);
		REQUIRE(storageAndRetrieval.getPacketStore(correctPacketStoreIds[2]).storedTelemetryPackets.size() == 4);
		REQUIRE(storageAndRetrieval.getPacketStore(correctPacketStoreIds[3]).storedTelemetryPackets.size() == 8);

		ServiceTests::reset();
		Services.reset();
	}
}

TEST_CASE("Copying packets in time window, from tag to tag") {
	SECTION("Both time-tags earlier than the earliest time-tag") {
		/**
		 * CASE 0:
		 *
		 * 	(tag1)-------(tag2)-------(earliest packet timestamp)-----(..more packets..)-----(latest packet timestamp)
		 * 				              left-most packet in deque	     tag2 somewhere inside   right-most packet in deque
		 */
		initializePacketStores();
		addTelemetryPacketsInPacketStores();

		REQUIRE(storageAndRetrieval.currentNumberOfPacketStores() == 4);
		auto packetStoreIds = validPacketStoreIds();
		padWithZeros(packetStoreIds);

		// Empty the target packet store, so the copy can occur
		storageAndRetrieval.getPacketStore(packetStoreIds[2]).storedTelemetryPackets.clear();
		REQUIRE(storageAndRetrieval.getPacketStore(packetStoreIds[2]).storedTelemetryPackets.empty());

		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::CopyPacketsInTimeWindow, Message::TC, 1);

		uint8_t typeOfTimeWindow = StorageAndRetrievalService::TimeWindowType::FromTagToTag;
		Time::DefaultCUC timeTag1(0);
		Time::DefaultCUC timeTag2(1);
		auto fromPacketStoreId = packetStoreIds[0];
		auto toPacketStoreId = packetStoreIds[2];

		request.appendEnum8(typeOfTimeWindow);
		request.append<Time::DefaultCUC>(timeTag1);
		request.append<Time::DefaultCUC>(timeTag2);
		request.appendString(fromPacketStoreId);
		request.appendString(toPacketStoreId);

		MessageParser::execute(request);

		CHECK(ServiceTests::count() == 1);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::CopyOfPacketsFailed) == 1);
		auto& targetPacketStore = storageAndRetrieval.getPacketStore(toPacketStoreId);
		REQUIRE(targetPacketStore.storedTelemetryPackets.empty());

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("Time-tag1 earlier than the earliest stored time-tag, and time-tag2 in between the existing ones") {
		/**
		 * CASE 1:
		 *
		 * 	(tag1)--------(earliest packet timestamp)-----(..more packets..)-----(tag2)--------(latest packet timestamp)
		 * 				left-most packet in deque				tag2 somewhere inside		right-most packet in deque
		 */
		initializePacketStores();
		addTelemetryPacketsInPacketStores();

		REQUIRE(storageAndRetrieval.currentNumberOfPacketStores() == 4);
		auto packetStoreIds = validPacketStoreIds();
		padWithZeros(packetStoreIds);

		// Empty the target packet store, so the copy can occur
		storageAndRetrieval.getPacketStore(packetStoreIds[2]).storedTelemetryPackets.clear();
		REQUIRE(storageAndRetrieval.getPacketStore(packetStoreIds[2]).storedTelemetryPackets.empty());

		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::CopyPacketsInTimeWindow, Message::TC, 1);

		uint8_t typeOfTimeWindow = StorageAndRetrievalService::TimeWindowType::FromTagToTag;
		Time::DefaultCUC timeTag1(0);
		Time::DefaultCUC timeTag2(4);
		auto fromPacketStoreId = packetStoreIds[0];
		auto toPacketStoreId = packetStoreIds[2];

		request.appendEnum8(typeOfTimeWindow);
		request.append<Time::DefaultCUC>(timeTag1);
		request.append<Time::DefaultCUC>(timeTag2);
		request.appendString(fromPacketStoreId);
		request.appendString(toPacketStoreId);

		MessageParser::execute(request);

		CHECK(ServiceTests::count() == 0);
		auto& targetPacketStore = storageAndRetrieval.getPacketStore(toPacketStoreId);
		REQUIRE(targetPacketStore.storedTelemetryPackets.size() == 2);
		int index = 0;
		for (auto& tmPacket: targetPacketStore.storedTelemetryPackets) {
			REQUIRE(tmPacket.first == timestamps1[index++]);
		}

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("Both time-tags in between the stored timestamps") {
		/**
		 * CASE 2:
		 *
		 * 	(earlier packet timestamp)-------(tag1)-----(..more packets)-----(tag2)--------(latest packet timestamp)
		 * 	left-most packet in deque						both tag1 and tag2 inside 		right-most packet in deque
		 */
		initializePacketStores();
		addTelemetryPacketsInPacketStores();

		REQUIRE(storageAndRetrieval.currentNumberOfPacketStores() == 4);
		auto packetStoreIds = validPacketStoreIds();
		padWithZeros(packetStoreIds);

		// Empty the target packet store, so the copy can occur
		storageAndRetrieval.getPacketStore(packetStoreIds[2]).storedTelemetryPackets.clear();
		REQUIRE(storageAndRetrieval.getPacketStore(packetStoreIds[2]).storedTelemetryPackets.empty());

		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::CopyPacketsInTimeWindow, Message::TC, 1);

		uint8_t typeOfTimeWindow = StorageAndRetrievalService::TimeWindowType::FromTagToTag;
		Time::DefaultCUC timeTag1(35);
		Time::DefaultCUC timeTag2(52);
		auto fromPacketStoreId = packetStoreIds[3];
		auto toPacketStoreId = packetStoreIds[2];

		request.appendEnum8(typeOfTimeWindow);
		request.append<Time::DefaultCUC>(timeTag1);
		request.append<Time::DefaultCUC>(timeTag2);
		request.appendString(fromPacketStoreId);
		request.appendString(toPacketStoreId);

		MessageParser::execute(request);

		CHECK(ServiceTests::count() == 0);
		auto& targetPacketStore = storageAndRetrieval.getPacketStore(toPacketStoreId);
		REQUIRE(targetPacketStore.storedTelemetryPackets.size() == 4);
		int index = 3;
		for (auto& tmPacket: targetPacketStore.storedTelemetryPackets) {
			REQUIRE(tmPacket.first == timestamps4[index++]);
		}

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("Time-tag1 in between the stored Time::DefaultCUC and tag2 larger than the max timestamp") {
		/**
		 * CASE 3:
		 *
		 * 	(earlier packet timestamp)-------(tag1)-----(..more packets)-----(latest packet timestamp)--------(tag2)
		 * 	left-most packet in deque		tag1 inside						right-most packet in deque
		 */
		initializePacketStores();
		addTelemetryPacketsInPacketStores();

		REQUIRE(storageAndRetrieval.currentNumberOfPacketStores() == 4);
		auto packetStoreIds = validPacketStoreIds();
		padWithZeros(packetStoreIds);

		// Empty the target packet store, so the copy can occur
		storageAndRetrieval.getPacketStore(packetStoreIds[2]).storedTelemetryPackets.clear();
		REQUIRE(storageAndRetrieval.getPacketStore(packetStoreIds[2]).storedTelemetryPackets.empty());

		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::CopyPacketsInTimeWindow, Message::TC, 1);

		uint8_t typeOfTimeWindow = StorageAndRetrievalService::TimeWindowType::FromTagToTag;
		Time::DefaultCUC timeTag1(3);
		Time::DefaultCUC timeTag2(27);
		auto fromPacketStoreId = packetStoreIds[1];
		auto toPacketStoreId = packetStoreIds[2];

		request.appendEnum8(typeOfTimeWindow);
		request.append<Time::DefaultCUC>(timeTag1);
		request.append<Time::DefaultCUC>(timeTag2);
		request.appendString(fromPacketStoreId);
		request.appendString(toPacketStoreId);

		MessageParser::execute(request);

		CHECK(ServiceTests::count() == 0);
		auto& targetPacketStore = storageAndRetrieval.getPacketStore(toPacketStoreId);
		REQUIRE(targetPacketStore.storedTelemetryPackets.size() == 3);
		int index = 2;
		for (auto& tmPacket: targetPacketStore.storedTelemetryPackets) {
			REQUIRE(tmPacket.first == timestamps2[index++]);
		}

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("Both time-tags larger than largest stored time-tag") {
		/**
		 * CASE 4:
		 *
		 * 	(earliest packet timestamp)-----(..more packets..)-----(latest packet timestamp)-----(tag1)-------(tag2)
		 *   left-most packet in deque	     tag2 somewhere inside   right-most packet in deque
		 */
		initializePacketStores();
		addTelemetryPacketsInPacketStores();

		REQUIRE(storageAndRetrieval.currentNumberOfPacketStores() == 4);
		auto packetStoreIds = validPacketStoreIds();
		padWithZeros(packetStoreIds);

		// Empty the target packet store, so the copy can occur
		storageAndRetrieval.getPacketStore(packetStoreIds[2]).storedTelemetryPackets.clear();
		REQUIRE(storageAndRetrieval.getPacketStore(packetStoreIds[2]).storedTelemetryPackets.empty());

		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::CopyPacketsInTimeWindow, Message::TC, 1);

		uint8_t typeOfTimeWindow = StorageAndRetrievalService::TimeWindowType::FromTagToTag;
		Time::DefaultCUC timeTag1(12);
		Time::DefaultCUC timeTag2(14);
		auto fromPacketStoreId = packetStoreIds[0];
		auto toPacketStoreId = packetStoreIds[2];

		request.appendEnum8(typeOfTimeWindow);
		request.append<Time::DefaultCUC>(timeTag1);
		request.append<Time::DefaultCUC>(timeTag2);
		request.appendString(fromPacketStoreId);
		request.appendString(toPacketStoreId);

		MessageParser::execute(request);

		CHECK(ServiceTests::count() == 1);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::CopyOfPacketsFailed) == 1);
		auto& targetPacketStore = storageAndRetrieval.getPacketStore(toPacketStoreId);
		REQUIRE(targetPacketStore.storedTelemetryPackets.empty());

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("Invalid packet store requested") {
		initializePacketStores();
		addTelemetryPacketsInPacketStores();

		REQUIRE(storageAndRetrieval.currentNumberOfPacketStores() == 4);
		auto correctPacketStoreIds = validPacketStoreIds();
		auto wrongPacketStoreIds = invalidPacketStoreIds();
		padWithZeros(correctPacketStoreIds);

		// Empty the target packet store, so the copy can occur
		storageAndRetrieval.getPacketStore(correctPacketStoreIds[2]).storedTelemetryPackets.clear();
		REQUIRE(storageAndRetrieval.getPacketStore(correctPacketStoreIds[2]).storedTelemetryPackets.empty());

		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::CopyPacketsInTimeWindow, Message::TC, 1);

		uint8_t typeOfTimeWindow = StorageAndRetrievalService::TimeWindowType::FromTagToTag;
		Time::DefaultCUC timeTag1(3);
		Time::DefaultCUC timeTag2(27);
		auto fromPacketStoreId = wrongPacketStoreIds[0];
		auto toPacketStoreId = correctPacketStoreIds[2];

		request.appendEnum8(typeOfTimeWindow);
		request.append<Time::DefaultCUC>(timeTag1);
		request.append<Time::DefaultCUC>(timeTag2);
		request.appendString(fromPacketStoreId);
		request.appendString(toPacketStoreId);

		MessageParser::execute(request);

		CHECK(ServiceTests::count() == 1);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::NonExistingPacketStore) == 1);
		REQUIRE(storageAndRetrieval.getPacketStore(toPacketStoreId).storedTelemetryPackets.empty());

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("Invalid time window requested") {
		initializePacketStores();
		addTelemetryPacketsInPacketStores();

		REQUIRE(storageAndRetrieval.currentNumberOfPacketStores() == 4);
		auto packetStoreIds = validPacketStoreIds();
		padWithZeros(packetStoreIds);

		// Empty the target packet store, so the copy can occur
		storageAndRetrieval.getPacketStore(packetStoreIds[2]).storedTelemetryPackets.clear();
		REQUIRE(storageAndRetrieval.getPacketStore(packetStoreIds[2]).storedTelemetryPackets.empty());

		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::CopyPacketsInTimeWindow, Message::TC, 1);

		uint8_t typeOfTimeWindow = StorageAndRetrievalService::TimeWindowType::FromTagToTag;
		Time::DefaultCUC timeTag1(26);
		Time::DefaultCUC timeTag2(17);
		auto fromPacketStoreId = packetStoreIds[0];
		auto toPacketStoreId = packetStoreIds[2];

		request.appendEnum8(typeOfTimeWindow);
		request.append<Time::DefaultCUC>(timeTag1);
		request.append<Time::DefaultCUC>(timeTag2);
		request.appendString(fromPacketStoreId);
		request.appendString(toPacketStoreId);

		MessageParser::execute(request);

		CHECK(ServiceTests::count() == 1);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::InvalidTimeWindow) == 1);
		REQUIRE(storageAndRetrieval.getPacketStore(toPacketStoreId).storedTelemetryPackets.empty());

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("Destination packet not empty") {
		initializePacketStores();
		addTelemetryPacketsInPacketStores();

		REQUIRE(storageAndRetrieval.currentNumberOfPacketStores() == 4);
		auto packetStoreIds = validPacketStoreIds();
		padWithZeros(packetStoreIds);

		REQUIRE(not storageAndRetrieval.getPacketStore(packetStoreIds[2]).storedTelemetryPackets.empty());

		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::CopyPacketsInTimeWindow, Message::TC, 1);

		uint8_t typeOfTimeWindow = StorageAndRetrievalService::TimeWindowType::FromTagToTag;
		Time::DefaultCUC timeTag1(3);
		Time::DefaultCUC timeTag2(7);
		auto fromPacketStoreId = packetStoreIds[0];
		auto toPacketStoreId = packetStoreIds[2];

		request.appendEnum8(typeOfTimeWindow);
		request.append<Time::DefaultCUC>(timeTag1);
		request.append<Time::DefaultCUC>(timeTag2);
		request.appendString(fromPacketStoreId);
		request.appendString(toPacketStoreId);

		MessageParser::execute(request);

		CHECK(ServiceTests::count() == 1);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::DestinationPacketStoreNotEmtpy) == 1);

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("No packets contained into the requested time-window") {
		initializePacketStores();
		addTelemetryPacketsInPacketStores();

		REQUIRE(storageAndRetrieval.currentNumberOfPacketStores() == 4);
		auto packetStoreIds = validPacketStoreIds();
		padWithZeros(packetStoreIds);

		// Empty the target packet store, so the copy can occur
		storageAndRetrieval.getPacketStore(packetStoreIds[2]).storedTelemetryPackets.clear();
		REQUIRE(storageAndRetrieval.getPacketStore(packetStoreIds[2]).storedTelemetryPackets.empty());

		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::CopyPacketsInTimeWindow, Message::TC, 1);

		uint8_t typeOfTimeWindow = StorageAndRetrievalService::TimeWindowType::FromTagToTag;
		Time::DefaultCUC timeTag1(0);
		Time::DefaultCUC timeTag2(3);
		auto fromPacketStoreId = packetStoreIds[3];
		auto toPacketStoreId = packetStoreIds[2];

		request.appendEnum8(typeOfTimeWindow);
		request.append<Time::DefaultCUC>(timeTag1);
		request.append<Time::DefaultCUC>(timeTag2);
		request.appendString(fromPacketStoreId);
		request.appendString(toPacketStoreId);

		MessageParser::execute(request);

		CHECK(ServiceTests::count() == 1);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::CopyOfPacketsFailed) == 1);
		CHECK(storageAndRetrieval.getPacketStore(toPacketStoreId).storedTelemetryPackets.empty());

		ServiceTests::reset();
		Services.reset();
	}
}

TEST_CASE("Copying packets in time window, after time-tag") {
	SECTION("Time-tag in between the stored time-tags") {
		initializePacketStores();
		addTelemetryPacketsInPacketStores();

		REQUIRE(storageAndRetrieval.currentNumberOfPacketStores() == 4);
		auto packetStoreIds = validPacketStoreIds();
		padWithZeros(packetStoreIds);

		// Empty the target packet store, so the copy can occur
		storageAndRetrieval.getPacketStore(packetStoreIds[2]).storedTelemetryPackets.clear();
		REQUIRE(storageAndRetrieval.getPacketStore(packetStoreIds[2]).storedTelemetryPackets.empty());

		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::CopyPacketsInTimeWindow, Message::TC, 1);

		uint8_t typeOfTimeWindow = StorageAndRetrievalService::TimeWindowType::AfterTimeTag;
		Time::DefaultCUC timeTag1(6);
		auto fromPacketStoreId = packetStoreIds[0];
		auto toPacketStoreId = packetStoreIds[2];

		request.appendEnum8(typeOfTimeWindow);
		request.append<Time::DefaultCUC>(timeTag1);
		request.appendString(fromPacketStoreId);
		request.appendString(toPacketStoreId);

		MessageParser::execute(request);

		CHECK(ServiceTests::count() == 0);
		auto& targetPacketStore = storageAndRetrieval.getPacketStore(toPacketStoreId);
		REQUIRE(targetPacketStore.storedTelemetryPackets.size() == 3);
		etl::array<Time::DefaultCUC, 3> expectedTimestamps = {Time::DefaultCUC(7), Time::DefaultCUC(9), Time::DefaultCUC(11)};
		Time::DefaultCUC existingTimestamps[3];

		int index = 0;
		for (auto& tmPacket: targetPacketStore.storedTelemetryPackets) {
			existingTimestamps[index++] = tmPacket.first;
		}
		REQUIRE(
		    std::equal(std::begin(expectedTimestamps), std::end(expectedTimestamps), std::begin(existingTimestamps)));

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("Time-tag earlier than the earliest stored time-tag") {
		initializePacketStores();
		addTelemetryPacketsInPacketStores();

		REQUIRE(storageAndRetrieval.currentNumberOfPacketStores() == 4);
		auto packetStoreIds = validPacketStoreIds();
		padWithZeros(packetStoreIds);

		// Empty the target packet store, so the copy can occur
		storageAndRetrieval.getPacketStore(packetStoreIds[2]).storedTelemetryPackets.clear();
		REQUIRE(storageAndRetrieval.getPacketStore(packetStoreIds[2]).storedTelemetryPackets.empty());

		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::CopyPacketsInTimeWindow, Message::TC, 1);

		uint8_t typeOfTimeWindow = StorageAndRetrievalService::TimeWindowType::AfterTimeTag;
		Time::DefaultCUC timeTag1(1);
		auto fromPacketStoreId = packetStoreIds[0];
		auto toPacketStoreId = packetStoreIds[2];

		request.appendEnum8(typeOfTimeWindow);
		request.append<Time::DefaultCUC>(timeTag1);
		request.appendString(fromPacketStoreId);
		request.appendString(toPacketStoreId);

		MessageParser::execute(request);

		CHECK(ServiceTests::count() == 0);
		auto& targetPacketStore = storageAndRetrieval.getPacketStore(toPacketStoreId);
		REQUIRE(targetPacketStore.storedTelemetryPackets.size() == 6);
		Time::DefaultCUC existingTimestamps[6];

		int index = 0;
		for (auto& tmPacket: targetPacketStore.storedTelemetryPackets) {
			existingTimestamps[index++] = tmPacket.first;
		}
		REQUIRE(std::equal(std::begin(timestamps1), std::end(timestamps1), std::begin(existingTimestamps)));

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("Time-tag larger than the largest stored time-tag") {
		initializePacketStores();
		addTelemetryPacketsInPacketStores();

		REQUIRE(storageAndRetrieval.currentNumberOfPacketStores() == 4);
		auto packetStoreIds = validPacketStoreIds();
		padWithZeros(packetStoreIds);

		// Empty the target packet store, so the copy can occur
		storageAndRetrieval.getPacketStore(packetStoreIds[2]).storedTelemetryPackets.clear();
		REQUIRE(storageAndRetrieval.getPacketStore(packetStoreIds[2]).storedTelemetryPackets.empty());

		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::CopyPacketsInTimeWindow, Message::TC, 1);

		uint8_t typeOfTimeWindow = StorageAndRetrievalService::TimeWindowType::AfterTimeTag;
		Time::DefaultCUC timeTag1(25);
		auto fromPacketStoreId = packetStoreIds[0];
		auto toPacketStoreId = packetStoreIds[2];

		request.appendEnum8(typeOfTimeWindow);
		request.append<Time::DefaultCUC>(timeTag1);
		request.appendString(fromPacketStoreId);
		request.appendString(toPacketStoreId);

		MessageParser::execute(request);

		CHECK(ServiceTests::count() == 1);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::CopyOfPacketsFailed) == 1);
		auto& targetPacketStore = storageAndRetrieval.getPacketStore(toPacketStoreId);
		REQUIRE(targetPacketStore.storedTelemetryPackets.empty());

		ServiceTests::reset();
		Services.reset();
	}
}

TEST_CASE("Copying packets in time window, before time-tag") {
	SECTION("Time-tag in between the stored time-tags") {
		initializePacketStores();
		addTelemetryPacketsInPacketStores();

		REQUIRE(storageAndRetrieval.currentNumberOfPacketStores() == 4);
		auto packetStoreIds = validPacketStoreIds();
		padWithZeros(packetStoreIds);

		// Empty the target packet store, so the copy can occur
		storageAndRetrieval.getPacketStore(packetStoreIds[2]).storedTelemetryPackets.clear();
		REQUIRE(storageAndRetrieval.getPacketStore(packetStoreIds[2]).storedTelemetryPackets.empty());

		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::CopyPacketsInTimeWindow, Message::TC, 1);

		uint8_t typeOfTimeWindow = StorageAndRetrievalService::TimeWindowType::BeforeTimeTag;
		Time::DefaultCUC timeTag2(6);
		auto fromPacketStoreId = packetStoreIds[0];
		auto toPacketStoreId = packetStoreIds[2];

		request.appendEnum8(typeOfTimeWindow);
		request.append<Time::DefaultCUC>(timeTag2);
		request.appendString(fromPacketStoreId);
		request.appendString(toPacketStoreId);

		MessageParser::execute(request);

		CHECK(ServiceTests::count() == 0);
		auto& targetPacketStore = storageAndRetrieval.getPacketStore(toPacketStoreId);
		REQUIRE(targetPacketStore.storedTelemetryPackets.size() == 3);
		etl::array<Time::DefaultCUC, 3> expectedTimestamps = {Time::DefaultCUC(2), Time::DefaultCUC(4), Time::DefaultCUC(5)};
		Time::DefaultCUC existingTimestamps[3];

		int index = 0;
		for (auto& tmPacket: targetPacketStore.storedTelemetryPackets) {
			existingTimestamps[index++] = tmPacket.first;
		}
		REQUIRE(
		    std::equal(std::begin(expectedTimestamps), std::end(expectedTimestamps), std::begin(existingTimestamps)));

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("Time-tag larger than the largest stored time-tag") {
		initializePacketStores();
		addTelemetryPacketsInPacketStores();

		REQUIRE(storageAndRetrieval.currentNumberOfPacketStores() == 4);
		auto packetStoreIds = validPacketStoreIds();
		padWithZeros(packetStoreIds);

		// Empty the target packet store, so the copy can occur
		storageAndRetrieval.getPacketStore(packetStoreIds[2]).storedTelemetryPackets.clear();
		REQUIRE(storageAndRetrieval.getPacketStore(packetStoreIds[2]).storedTelemetryPackets.empty());

		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::CopyPacketsInTimeWindow, Message::TC, 1);

		uint8_t typeOfTimeWindow = StorageAndRetrievalService::TimeWindowType::BeforeTimeTag;
		Time::DefaultCUC timeTag2(56);
		auto fromPacketStoreId = packetStoreIds[0];
		auto toPacketStoreId = packetStoreIds[2];

		request.appendEnum8(typeOfTimeWindow);
		request.append<Time::DefaultCUC>(timeTag2);
		request.appendString(fromPacketStoreId);
		request.appendString(toPacketStoreId);

		MessageParser::execute(request);

		CHECK(ServiceTests::count() == 0);
		auto& targetPacketStore = storageAndRetrieval.getPacketStore(toPacketStoreId);
		REQUIRE(targetPacketStore.storedTelemetryPackets.size() == 6);
		Time::DefaultCUC existingTimestamps[6];

		int index = 0;
		for (auto& tmPacket: targetPacketStore.storedTelemetryPackets) {
			existingTimestamps[index++] = tmPacket.first;
		}
		REQUIRE(std::equal(std::begin(timestamps1), std::end(timestamps1), std::begin(existingTimestamps)));

		ServiceTests::reset();
		Services.reset();
	}

	SECTION("Time-tag earlier than the earliest stored time-tag") {
		initializePacketStores();
		addTelemetryPacketsInPacketStores();

		REQUIRE(storageAndRetrieval.currentNumberOfPacketStores() == 4);
		auto packetStoreIds = validPacketStoreIds();
		padWithZeros(packetStoreIds);

		// Empty the target packet store, so the copy can occur
		storageAndRetrieval.getPacketStore(packetStoreIds[2]).storedTelemetryPackets.clear();
		REQUIRE(storageAndRetrieval.getPacketStore(packetStoreIds[2]).storedTelemetryPackets.empty());

		Message request(StorageAndRetrievalService::ServiceType,
		                StorageAndRetrievalService::MessageType::CopyPacketsInTimeWindow, Message::TC, 1);

		uint8_t typeOfTimeWindow = StorageAndRetrievalService::TimeWindowType::BeforeTimeTag;
		Time::DefaultCUC timeTag2(1);
		auto fromPacketStoreId = packetStoreIds[0];
		auto toPacketStoreId = packetStoreIds[2];

		request.appendEnum8(typeOfTimeWindow);
		request.append<Time::DefaultCUC>(timeTag2);
		request.appendString(fromPacketStoreId);
		request.appendString(toPacketStoreId);

		MessageParser::execute(request);

		CHECK(ServiceTests::count() == 1);
		CHECK(ServiceTests::countThrownErrors(ErrorHandler::CopyOfPacketsFailed) == 1);
		auto& targetPacketStore = storageAndRetrieval.getPacketStore(toPacketStoreId);
		REQUIRE(targetPacketStore.storedTelemetryPackets.empty());

		ServiceTests::reset();
		Services.reset();
	}
}
