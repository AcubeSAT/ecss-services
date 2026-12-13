#include "ECSS_Configuration.hpp"
#ifdef SERVICE_MEMORY

#include "Services/MemoryManagementService.hpp"
#include "Platform/x86/Helpers/TestMemory.hpp"

TestMemory testMemory;

void MemoryManagementService::initializeMemoryVector() {
	memoryVector.push_back(etl::ref(static_cast<Memory&>(testMemory)));
}

#ifdef SERVICE_MEMORY_OBJECTS
void MemoryManagementService::StructuredDataMemoryManagement::startRequest(Message& request) const {
	execute(request);
}
#endif

#endif
