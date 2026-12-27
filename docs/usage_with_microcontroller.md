# Usage with a microcontroller {#usage-mcu}

@tableofcontents

ecss-services relies on many functions that may not be readily available to a microcontroller, such as printing,
getting the time, transmitting packets etc. That's why you will have to implement a few simple functions by yourself
when porting this library to a microcontroller.

The library is also attempting to be modular enough to support the needs of your own spacecraft. After setting it up,
you will be able to specify your own parameters, functions, events, and other definitions. All limits and numeric
constants are not hard-coded, but can be modified in @ref ECSSDefinitions.

@attention The ecss-services repository is not designed to be used as a static or dynamic library. Due to the embedded
nature of the project, ecss-services may have a different binary output for every different usecase. You will need to
compile this library independently for different projects.

## Examples

Some people have already integrated this library with their own code:

- [AcubeSAT OBC Software](https://gitlab.com/acubesat/obc/obc-software), integration with ATSAMV71Q21 and FreeRTOS
- [AcubeSAT FDIR Thesis](https://github.com/kongr45gpen/fdir-demo), integration with ATSAMV71Q21 and FreeRTOS
- [AcubeSAT OBC Mockup](https://gitlab.com/acubesat/obc/mockup-4), integration with STM32L4S9 and FreeRTOS

## The Platform directory

ecss-services declares some basic functions, but does not implement them. You, the user of this library, must write the
code for these functions that will make them work on your platform.

The `inc/Platform` and `src/Platform` directories contain some platform-specific code that has already been prepared.
The **x86** subdirectory includes all the code necessary to run on a Linux platform, i.e. your computer. This code is
only used when building for a desktop environment, and is not compiled when building for a microcontroller.

## Configuration
You will need to create an `ECSS_Configuration.hpp` file in an included directory to define which services should be
built. See `inc/Platform/x86/ECSS_Configuration.hpp` for an example.

## Functions to implement

The following sections list and explain the functions that need to be implemented by library users. It is enough to
place the function body inside a compiled `.cpp` file. Otherwise, the linker will show errors about undefined functions.

For more details on the requirements, arguments and return values of each function, refer to their respective
documentation.

### Filesystem

Define `SERVICE_MEMORY_OBJECTS` with `SERVICE_MEMORY` for ST[06] file transfers. Leave it undefined for
raw memory access only. Define `SERVICE_FILE_MANAGEMENT` separately for ST[23].
See [Filesystem Implementation](filesystem.md) for the required platform functions.

### Logger

The logger is responsible for outputting messages through a serial interface used for debugging purposes.

You need to define the following function:

```cpp
void Logger::log(Logger::LogLevel level, etl::istring & message);
```

This function is responsible for getting a log level and log message, and outputting them through a serial port that can
be inspected by the developers. It is suggested to add any extra information that is available, e.g. current time or
execution thread.

An example definition can be as follows:

```cpp
void Logger::log(Logger::LogLevel level, etl::istring &message) {
    etl::string<20> time;
    etl::to_string(MCU_Get_Time(), time);

    etl::string<250> output;
    output.append(time);
    output.append(" ");
    output.append(message);

    MCU_Serial_Write(output);
}
```

#### Setting the log level

You will also need to set the **minimum log level** of your application by setting the relevant `LOGLEVEL` constants.

For example, you can add this to your `CMakeLists.txt` to log all messages:

```cmake
add_compile_definitions(LOGLEVEL_TRACE)
```

For a list of all possible log levels, refer to the documentation of the Logger.

@note If you want to have different log levels for different parts of your application, you can
use [`target_compile_definitions`](https://cmake.org/cmake/help/latest/command/target_compile_definitions.html).

@note All logs with a level lower than the specified one will not be compiled at all, and will not be included in any
form in the resulting binary. This means that disabled log messages _will not_ have any negative impact on the
performance and size of your program.

### Message transmission

Whenever PUS telemetry is generated, it needs to be stored, transmitted or sent to a receiver. PUS functions will call @ref Service::handleMessage to do this every time a telemetry packet is generated.

This function performs the following:
1. Calls @ref Service::platformSpecificHandleMessage(), a platform-specific callback, for any misc functionality
(e.g. logging).
2. Stores the packet in the interested packet stores (if **ST[15] - on-board storage** is enabled), time-stamped with
the time tag that `Message::finalize()` sets
3. Calls @ref Service::releaseMessage(), a platform-specific callback, if the real-time forwarding configuration of
**ST[14] - real-time forwarding control** contains the message type (or unconditionally, when ST[14] is not enabled)

In @ref Service::releaseMessage() function, you can transmit the message internally or send it through an interface for 
debugging.

In @ref Service::platformSpecificHandleMessage() function, you can handle anything that isn't fitting in the @ref 
Service::releaseMessage() functionality. It runs for every TM, including the ones that ST[14] blocks. Only @ref
Service::releaseMessage() transmits messages.

Examples follow: 

```cpp
void Service::platformSpecificHandleMessage(Message& message) {
    LOG_DEBUG << "New TM[" << static_cast<int>(message.serviceType) << "," << static_cast<int>(message.messageType) << "]";
}
```

A second function that needs to be implemented is @ref Service::releaseMessage, which is specific to ST[14] - Real 
Time Forwarding Service. This function defines what happens when a TM is allowed to be forwarded to GS in real time.

```cpp
void Service::releaseMessage(Message& message) {
	MCU_Antenna_Transmit(message.data, message.dataSize);

	LOG_DEBUG << "Just sent ST[" << static_cast<int>(message.serviceType) << "] message";
}
```

### Error handling

The @ref ErrorHandler::logError is responsible for logging errors for debugging purposes.

@note Any generated errors are already transmitted to the ground segment via @ref Service::handleMessage. The @ref
ErrorHandler::logError function is used strictly for debugging purposes, and can be left empty if desired.

An example definition can be as follows:

```cpp
template <typename ErrorType>
void ErrorHandler::logError(const Message& message, ErrorType errorType) {
	LOG_ERROR << "Error in ["
        << static_cast<uint16_t>(message.serviceType)
        << ", " << static_cast<uint16_t>(message.messageType)
        << "]: " << errorType;
}

template <typename ErrorType>
void ErrorHandler::logError(ErrorType errorType) {
	LOG_ERROR << "Error: " << errorType;
}
```

To log failed ETL checks, such as a push onto a full container, call @ref ErrorHandler::registerEtlErrorLogger. For
example, you can add this to your `ErrorHandler.cpp`:

```cpp
[[maybe_unused]] const int etlErrorLoggerRegistered = (ErrorHandler::registerEtlErrorLogger(), 0);
```

If an ETL check can fail in an interrupt handler, your `Logger::log` must be safe to call there.

ETL does not call `assert()` on a failed check, even in builds that define `DEBUG`. If you want the program to halt,
register your own callback in place of the error logger.

### Using the Timer

A significant portion of the PUS functionalities uses timestamps, for example in order to compare message reception times,
or reporting event times as telemetry. However, time tracking is performed by the hardware, so the time-related functions
existing in the Services should be re-implemented, as the current functions contain dummy values. The **TimeGetter** class
is responsible for giving access to a Real-Time Clock, enabling the above capabilities.

#### Getting the current UTC time

The **getCurrentTimeUTC** function computes the current UTC time. In order to actually acquire the current time,
modify the arguments (which are dummy by default), so that they correspond to their real values. An example is given
below.

```cpp
UTCTimestamp TimeGetter::getCurrentTimeUTC() {
	UTCTimestamp currentTime(onBoardYear, onBoardMonth, onBoardDay, onBoardHour, onBoardMinute, onBoardSecond);
	return currentTime;
}
```

## Service initialisation

Platform-specific code also gives a chance to every Service to use pre-initialised entities (e.g. parameters, monitoring
definitions etc.) during boot. The following functions are called at initialisation:

1. @ref ParameterService::initializeParameterMap

An example definition can be as follows:

```cpp
Parameter<uint8_t> parameter1(200);
Parameter<uint8_t> parameter2(150);
Parameter<uint8_t> parameter3(100);

void ParameterService::initializeParameterMap() {
	parameters = {{0, parameter1}, {1, parameter2}, {2, parameter3}};
}
```
2. @ref TimeBasedSchedulingService::notifyNewActivityAddition

The TimeBasedSchedulingService is responsible for storing the activities/TCs to be executed. However, if this list of 
stored activities is emptied, the Platform Task responsible to execute these TCs should be paused. With this 
function, a notifier can be implemented and called by `TimeBasedScheduling::insertActivities()` to notify the 
Task to restart after a new activity is inserted.

An example implementation for FreeRTOS can be as follows:
```cpp
void TimeBasedSchedulingService::notifyNewActivityAddition() {
    if (scheduledActivities.size() >= 1) {
        xTaskNotify(TaskList::timeBasedSchedulingTask->taskHandle, 0, eNoAction);
    }
}
```

3. @ref ParameterStatisticsService::initializeStatisticsMap

The function is called by the constructor of the class, making sure that the statistics will be initialized properly
after creating an instance of the ST04 Service. This function should be implemented according to the specific
needs, structure and parameters of an individual project. It adds a statistic for each of the selected parameter IDs,
with its own sampling interval in milliseconds. A sampling interval can't be longer than the reporting interval. An
example is provided below:

```cpp
namespace PlatformParameters {
    enum ParameterIDs : uint16_t {
        OnBoardMinute = 0,
        Temperature = 1,
    };
}

void ParameterStatisticsService::initializeStatisticsMap() {
    Statistic statistic;
    statistic.setSelfSamplingInterval(100);
    statisticsMap.insert({PlatformParameters::OnBoardMinute, statistic});
    statisticsMap.insert({PlatformParameters::Temperature, statistic});
}
```

The platform must also call @ref ParameterStatisticsService::evaluateStatistics to sample the parameters and send the
periodic reports. The function returns the time until the next sample or report. An example implementation for FreeRTOS
can be as follows:

```cpp
void statisticsTask() {
    TickType_t previousTick = xTaskGetTickCount();

    while (true) {
        const TickType_t currentTick = xTaskGetTickCount();
        const uint32_t elapsedMs = (currentTick - previousTick) * portTICK_PERIOD_MS;
        previousTick = currentTick;

        const uint32_t delayMs = Services.parameterStatistics.evaluateStatistics(elapsedMs);
        vTaskDelay(pdMS_TO_TICKS(etl::clamp<uint32_t>(delayMs, portTICK_PERIOD_MS, 1000)));
    }
}
```

The task sleeps for at least one tick, because a delay of zero ticks would block every task with a lower priority. It
sleeps for at most one second, because a TC[4,4] or TC[4,6] can change an interval while it sleeps.

4. @ref FunctionManagementService::initializeFunctionMap

The FunctionManagementService is responsible for managing functionality regarding arbitrarily executing functions, 
after receiving a telecommand (TC). Towards that goal, each platform needs to initialize their own map that stores 
references to a function. For example, we can define a function, and then initialize the map with the function name 
as key, and the function reference as value. Example code is shown below:

The `include` function from the FunctionManagementService class is used to add a function to the map, with proper 
handling of the function name and reference.

```cpp
void st08FunctionTest(String<ECSSFunctionMaxArgLength> a) {
	PlatformParameters::parameter35.setValue(static_cast<uint8_t>(a[0]));
	// ...do other stuff...
}

void FunctionManagementService::initializeFunctionMap() {
    FunctionManagementService::include("st08FunctionTest", &st08FunctionTest);
}
```

5. @ref StorageAndRetrievalService::initializeStorageAndRetrievalServiceStructures

The StorageAndRetrievalService is responsible for storing generated telemetry in packet stores. Towards that goal, each
platform needs to initialize their own packet store map - otherwise no telemetry will be stored. TC[15,x] requests carry
the packet store ID as `ECSSPacketStoreIdSize` bytes padded with zeros. An ID without the padding matches no request.
A `PacketStore` holds its packets. Create it in place in `packetStores`, not on the stack.

```cpp
void StorageAndRetrievalService::initializeStorageAndRetrievalServiceStructures() {
	PacketStoreId statsId("stats");
	statsId.append(ECSSPacketStoreIdSize - statsId.length(), 0);
	auto& stats = packetStores.emplace(statsId).first->second;
	stats.storageEnabled = true;
	stats.virtualChannel = VirtualChannelLimits.min;
}
```

The platform also defines @ref StorageAndRetrievalService::releaseRetrievedPacket, which sends a packet that a
retrieval takes from a packet store on the virtual channel of that packet store.

```cpp
void StorageAndRetrievalService::releaseRetrievedPacket(Message& packet, VirtualChannel virtualChannel) {
	MCU_Antenna_Transmit(virtualChannel, packet.data, packet.dataSize);
}
```

6. @ref PacketSelectionSubservice::initializePacketSelectionSubServiceStructures

The PacketSelectionSubservice is responsible for controlling the storage of generated telemetry in packet stores. 
Towards that goal, each platform needs to initialize their own controlledApplications vector and configuration of what
<ApplicationId, ServiceType, MessageType> is stored. As with packet stores, create the configuration in place.

```cpp
void PacketSelectionSubservice::initializePacketSelectionSubServiceStructures() {
	PacketStoreId statsId("stats");
	statsId.append(ECSSPacketStoreIdSize - statsId.length(), 0);
	packetStoreAppProcessConfig.emplace(statsId).first->second.addAllReportsOfApplication(ApplicationId);
}
```

7. @ref RealTimeForwardingControlService::initializeRealTimeForwardingServiceStructures

The RealTimeForwardingControlService gates which telemetry is released in real time. Each platform needs to initialize
the applicationProcessConfiguration with the message types that shall be forwarded by default, and the
controlledApplications vector with the application processes it controls.

```cpp
void RealTimeForwardingControlService::initializeRealTimeForwardingServiceStructures() {
	applicationProcessConfiguration.addAllReportsOfApplication(ApplicationId);
}
```

ST[14] and ST[15] also keep a list of the application processes they control, in `controlledApplications`. They can only
add report types for application processes in that list. The constructors add the application process that hosts the
service (`ApplicationId`), which counts towards `ECSSMaxControlledApplicationProcesses`. A platform that controls other
application processes adds them in `initializePacketSelectionSubServiceStructures()` and
`initializeRealTimeForwardingServiceStructures()`, so that they are added again after `Services.reset()`:

```cpp
controlledApplications.push_back(otherApplicationId);
```

## Receiving messages

After making sure that your code compiles, you need to provide a way of feeding received TC into the services. This can
be done easily:

```cpp
MessageParser::parse(etl::span<const uint8_t>(data, size));
```

You can use the rest of the @ref MessageParser functions if you have a more specific use-case.

8. @ref MemoryManagementService::initializeMemoryVector

`initializeMemoryVector` is a function member of the class MemoryManagementService and is invoked in the constructor of the class.
It's purpose is to initialize the memory vector that will include all the instances of the different types of memories.
Example code using a hypothetical `TestMemory` object:

```c++
TestMemory testMemory{0, std::numeric_limits<std::uintptr_t>::max()};

void MemoryManagementService::initializeMemoryVector() {
	memoryVector.push_back(etl::ref(static_cast<Memory&>(testMemory)));
}
```