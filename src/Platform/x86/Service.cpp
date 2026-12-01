#include "Service.hpp"
#include <Logger.hpp>
#include <MessageParser.hpp>
#include <iomanip>
#include <iostream>
#include <sstream>
#ifdef _MSC_VER
#include <winsock2.h>
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

#include <sstream>
#include <string>


class PacketSender {
private:
	const char* hostname = "127.0.0.1";
	const uint16_t port = 10015;
	sockaddr_in destination;
	int socket;

public:
	PacketSender() {
		socket = ::socket(AF_INET, SOCK_DGRAM, 0);
		destination.sin_family = AF_INET;
		destination.sin_port = htons(port);
		destination.sin_addr.s_addr = inet_addr(hostname);
	};

	~PacketSender() {
		#ifdef _MSC_VER
		closesocket(socket);
		#else
		close(socket);
		#endif
	};

	void sendPacketToYamcs(const Message& message) {
		// Add ECSS and CCSDS header
		String<CCSDSMaxMessageSize> createdPacket = MessageParser::compose(message);
		auto bytesSent = ::sendto(socket, createdPacket.c_str(), createdPacket.length(), 0, reinterpret_cast<sockaddr*>(&destination), sizeof(destination));
		LOG_DEBUG << bytesSent << " bytes sent";
	}
};

PacketSender packetSender;

/**
 * If set to true, the created messages will be sent to port 10025 on localhost for testing purposes.
 */
inline constexpr bool SendToYamcs = true;

void Service::releaseMessage(Message& message) {
	std::ostringstream ss;

	ss << "    " << ((message.packetType == Message::TM) ? "TM" : "TC") << "["
	   << std::hex
	   << static_cast<int>(message.serviceType) << "," // Ignore-MISRA
	   << static_cast<int>(message.messageType)        // Ignore-MISRA
	   << "] released!";
	LOG_DEBUG << ss.str();

	if constexpr (SendToYamcs) {
		packetSender.sendPacketToYamcs(message);
	}
}

void Service::platformSpecificHandleMessage(Message& message) {
	std::ostringstream ss;

	ss << "New " << ((message.packetType == Message::TM) ? "TM" : "TC") << "["
	   << std::hex
	   << static_cast<int>(message.serviceType) << "," // Ignore-MISRA
	   << static_cast<int>(message.messageType)        // Ignore-MISRA
	   << "] message! ";

	for (unsigned int i = 0; i < message.dataSize; i++) {
		ss << static_cast<int>(message.data[i]) << " "; // Ignore-MISRA
	}
	LOG_DEBUG << ss.str();
}
