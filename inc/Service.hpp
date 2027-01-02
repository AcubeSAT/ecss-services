#ifndef ECSS_SERVICES_SERVICE_HPP
#define ECSS_SERVICES_SERVICE_HPP

#include <cstdint>
#include "Helpers/TypeDefinitions.hpp"
#include "Message.hpp"

/**
 * @defgroup Services Services
 * ECSS Services implementations, as defined in ECSS-E-ST-70-41C. These services receive TC Messages, and output TM
 * Messages.
 */

/**
 * A spacecraft service, as defined in ECSS-E-ST-70-41C
 *
 * A member of the Service class should be used as a singleton, i.e. must be created only once in
 * the code
 */
class Service {
private:
	uint16_t messageTypeCounter = 0;

	/**
	 * Each platform implements this function. handleMessage calls it for every message, before ST[15] stores the
	 * message and before the ST[14] check. Only releaseMessage transmits messages.
	 */
	void platformSpecificHandleMessage(Message& message);

protected:
	/**
	 * The service type of this Service. For example, ST[12]'s serviceType is `12`.
	 * Specify this value in the constructor of your service.
	 */
	ServiceTypeNum serviceType{};

	/**
	 * Creates a new empty telemetry package originating from this service
	 *
	 * @param messageType The ID of the message type, as specified in the standard. For example,
	 *                    the TC[17,3] message has `messageType = 3`.
	 */
	Message createTM(MessageTypeNum messageType) const {
		return Message(serviceType, messageType, Message::TM);
	}

	/**
	 * Creates a telemetry response addressed to the source of the request (5.4.11.3.2a).
	 */
	Message createTM(MessageTypeNum messageType, const Message& request) const {
		return Message(serviceType, messageType, Message::TM, ApplicationId, request.sourceId);
	}

	/**
	 * Finalize the message for storage by ST[15] and forwarding by ST[14].
	 *
	 * @return True on successful finalization, even with forwarding disabled.
	 */
	bool handleMessage(Message& message);

	/**
	 * This function declared only to remind us that every service must have a function like
	 * this, but this particular function does actually nothing.
	 */
	void execute(Message& message);

	/**
	 * Default protected constructor for this Service
	 */
	Service() = default;

public:
	/**
	 * @brief Unimplemented copy constructor
	 *
	 * Does not allow Services should be copied. There should be only one instance for each Service.
	 */
	Service(Service const&) = delete;

	/**
	 * Unimplemented assignment operation
	 *
	 * Does not allow changing the instances of Services, as Services are singletons.
	 */
	void operator=(Service const&) = delete;

	/**
	 * Default destructor
	 */
	~Service() = default;

	/**
	 * Default move constructor
	 */
	Service(Service&& service) noexcept = default;

	/**
	 * Default move assignment operator
	 */
	Service& operator=(Service&& service) noexcept = default;

	/**
	 * Send a CCSDS idle packet directly to the platform without counting or storing an ECSS report.
	 */
	void sendIdlePacket();

	/**
	 * A platform implemented function that performs a "release" of a package. For example, an OBC subsystem might release
	 * a message through CAN to COMMS, or the Payload subsystem might release it towards OBC, so that OBC can store it.
	 */
	void releaseMessage(Message& message);
};

#endif // ECSS_SERVICES_SERVICE_HPP
