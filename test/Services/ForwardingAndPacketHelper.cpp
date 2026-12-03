#include <algorithm>
#include <iterator>
#include <limits>
#include "ForwardingAndPacketHelper.hpp"
#include "Helpers/AllReportTypes.hpp"
namespace ForwardingAndPacketHelper {
	/**
	 * In validInvalidAllReportsOfService and validInvalidAllReportsOfApp, the first application processes that ask for
	 * all report types.
	 */
	constexpr uint8_t ApplicationsAskingForAll = 2;

	/**
	 * Appends N3 and the report types that the requests use for the service type at \p serviceIndex.
	 */
	void appendReportTypesOfService(Message& request, uint8_t serviceIndex) {
		const auto messages = messagesOfService(serviceIndex);
		request.appendUint8(messages.size());

		for (auto messageType: messages) {
			request.append<MessageTypeNum>(messageType);
		}
	}

	void validReportTypes(Message& request) {
		request.appendUint8(std::size(applications));

		for (auto appID: applications) {
			request.append<ApplicationProcessId>(appID);
			request.appendUint8(std::size(services));

			for (uint8_t serviceIndex = 0; serviceIndex < std::size(services); serviceIndex++) {
				request.append<ServiceTypeNum>(services[serviceIndex]);
				appendReportTypesOfService(request, serviceIndex);
			}
		}
	}

	void duplicateReportTypes(Message& request) {
		constexpr uint8_t copiesOfReportType = 2;

		request.appendUint8(std::size(applications));

		for (auto appID: applications) {
			request.append<ApplicationProcessId>(appID);
			request.appendUint8(std::size(services));

			for (auto serviceType: services) {
				request.append<ServiceTypeNum>(serviceType);
				request.appendUint8(copiesOfReportType);

				for (uint8_t copy = 0; copy < copiesOfReportType; copy++) {
					request.append<MessageTypeNum>(messages1[0]);
				}
			}
		}
	}

	void validInvalidReportTypes(Message& request) {
		request.appendUint8(std::size(validInvalidApplications));

		for (uint8_t appIndex = 0; appIndex < std::size(validInvalidApplications); appIndex++) {
			request.append<ApplicationProcessId>(validInvalidApplications[appIndex]);
			const bool isFirstApplication = (appIndex == 0);
			const uint8_t numOfServicesPerApp = (isFirstApplication ? std::size(redundantServices) : std::size(services));
			const ServiceTypeNum* servicesToPick = (isFirstApplication ? redundantServices : services);
			request.appendUint8(numOfServicesPerApp);

			for (uint8_t serviceIndex = 0; serviceIndex < numOfServicesPerApp; serviceIndex++) {
				request.append<ServiceTypeNum>(servicesToPick[serviceIndex]);
				appendReportTypesOfService(request, serviceIndex);
			}
		}
	}

	void validAllReportsOfService(Message& request) {
		request.appendUint8(std::size(applications));

		for (auto appID: applications) {
			request.append<ApplicationProcessId>(appID);
			request.appendUint8(std::size(services));

			for (auto serviceType: services) {
				request.append<ServiceTypeNum>(serviceType);
				request.appendUint8(AllMessageTypes);
			}
		}
	}

	void validInvalidAllReportsOfService(Message& request) {
		request.appendUint8(std::size(validInvalidApplications));

		for (uint8_t appIndex = 0; appIndex < std::size(validInvalidApplications); appIndex++) {
			request.append<ApplicationProcessId>(validInvalidApplications[appIndex]);
			const bool isFirstApplication = (appIndex == 0);
			const uint8_t numOfServicesPerApp = (isFirstApplication ? std::size(redundantServices) : std::size(services));
			const ServiceTypeNum* servicesToPick = (isFirstApplication ? redundantServices : services);
			request.appendUint8(numOfServicesPerApp);

			for (uint8_t serviceIndex = 0; serviceIndex < numOfServicesPerApp; serviceIndex++) {
				request.append<ServiceTypeNum>(servicesToPick[serviceIndex]);
				if (appIndex < ApplicationsAskingForAll) {
					request.appendUint8(AllMessageTypes);
				} else {
					appendReportTypesOfService(request, serviceIndex);
				}
			}
		}
	}

	void validAllReportsOfApp(Message& request) {
		request.appendUint8(std::size(applications));

		for (auto appID: applications) {
			request.append<ApplicationProcessId>(appID);
			request.appendUint8(AllServiceTypes);
		}
	}

	void validInvalidAllReportsOfApp(Message& request) {
		request.appendUint8(std::size(validInvalidApplications));

		for (uint8_t appIndex = 0; appIndex < std::size(validInvalidApplications); appIndex++) {
			request.append<ApplicationProcessId>(validInvalidApplications[appIndex]);
			if (appIndex < ApplicationsAskingForAll) {
				request.appendUint8(AllServiceTypes);
				continue;
			}
			request.appendUint8(std::size(services));

			for (uint8_t serviceIndex = 0; serviceIndex < std::size(services); serviceIndex++) {
				request.append<ServiceTypeNum>(services[serviceIndex]);
				appendReportTypesOfService(request, serviceIndex);
			}
		}
	}

	uint8_t countServicesWithOneReportType() {
		return std::count_if(std::begin(allServices), std::end(allServices), [](ServiceTypeNum serviceType) {
			return AllReportTypes::findReportTypes(serviceType).size() == 1;
		});
	}

	etl::span<const MessageTypeNum> messagesOfService(uint8_t serviceIndex) {
		if (serviceIndex == 0) {
			return messages1;
		}
		return messages2;
	}

	void addUnusedServiceTypes(ApplicationProcessConfiguration& configuration, ApplicationProcessId applicationID,
	                           uint8_t serviceTypes) {
		for (ServiceTypeNum serviceType = FirstUnusedServiceType;
		     serviceType < std::numeric_limits<ServiceTypeNum>::max() and
		     configuration.countServicesOfApplication(applicationID) < serviceTypes;
		     serviceType++) {
			configuration.definitions.insert({std::make_pair(applicationID, serviceType), {}});
		}
	}

	void addUnusedMessageTypes(ApplicationProcessConfiguration::ReportTypeDefinitions& reportTypes, size_t count) {
		for (size_t offset = 0; offset < count; offset++) {
			reportTypes.push_back(static_cast<MessageTypeNum>(FirstUnusedMessageType + offset));
		}
	}
}
