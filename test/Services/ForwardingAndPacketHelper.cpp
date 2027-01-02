#include <algorithm>
#include <iterator>
#include <limits>
#include "ForwardingAndPacketHelper.hpp"
#include "Helpers/AllReportTypes.hpp"
#include "catch2/catch_all.hpp"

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
		const auto Messages = messagesOfService(serviceIndex);
		request.appendUint8(Messages.size());

		for (auto messageType: Messages) {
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
		constexpr uint8_t CopiesOfReportType = 2;

		request.appendUint8(std::size(applications));

		for (auto appID: applications) {
			request.append<ApplicationProcessId>(appID);
			request.appendUint8(std::size(services));

			for (auto serviceType: services) {
				request.append<ServiceTypeNum>(serviceType);
				request.appendUint8(CopiesOfReportType);

				for (uint8_t copy = 0; copy < CopiesOfReportType; copy++) {
					request.append<MessageTypeNum>(messages1[0]);
				}
			}
		}
	}

	void validInvalidReportTypes(Message& request) {
		request.appendUint8(std::size(validInvalidApplications));

		for (uint8_t appIndex = 0; appIndex < std::size(validInvalidApplications); appIndex++) {
			request.append<ApplicationProcessId>(validInvalidApplications[appIndex]);
			const bool IsFirstApplication = (appIndex == 0);
			const uint8_t NumOfServicesPerApp = (IsFirstApplication ? std::size(redundantServices) : std::size(services));
			const ServiceTypeNum* servicesToPick = (IsFirstApplication ? redundantServices : services);
			request.appendUint8(NumOfServicesPerApp);

			for (uint8_t serviceIndex = 0; serviceIndex < NumOfServicesPerApp; serviceIndex++) {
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
			const bool IsFirstApplication = (appIndex == 0);
			const uint8_t NumOfServicesPerApp = (IsFirstApplication ? std::size(redundantServices) : std::size(services));
			const ServiceTypeNum* servicesToPick = (IsFirstApplication ? redundantServices : services);
			request.appendUint8(NumOfServicesPerApp);

			for (uint8_t serviceIndex = 0; serviceIndex < NumOfServicesPerApp; serviceIndex++) {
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

	void checkAllReportsOfApp(const ApplicationProcessConfiguration& configuration) {
		REQUIRE(configuration.definitions.size() == std::size(allServices));
		for (const auto serviceType: allServices) {
			CAPTURE(serviceType);
			REQUIRE(configuration.isServiceAdded(ApplicationId, serviceType));
		}

		for (const auto& [serviceType, reportTypes]: AllReportTypes::MessagesOfService) {
			CAPTURE(serviceType);
			REQUIRE(not reportTypes.empty());
			const auto Definition = configuration.definitions.find(std::make_pair(ApplicationId, serviceType));
			REQUIRE(Definition != configuration.definitions.end());
			CHECK(std::equal(Definition->second.begin(), Definition->second.end(), reportTypes.begin(), reportTypes.end()));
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
