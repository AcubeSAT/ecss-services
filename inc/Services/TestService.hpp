#ifndef ECSS_SERVICES_TESTSERVICE_HPP
#define ECSS_SERVICES_TESTSERVICE_HPP

#include "Service.hpp"

/**
 * Implementation of the ST[17] test service
 *
 * @ingroup Services
 */
class TestService : public Service {
public:
	inline static constexpr ServiceTypeNum ServiceType = 17;

	enum MessageType : uint8_t {
		AreYouAliveTest = 1,
		AreYouAliveTestReport = 2,
		OnBoardConnectionTest = 3,
		OnBoardConnectionTestReport = 4,
	};

	TestService() {
		serviceType = ServiceType;
	}

	/**
	 * Check the request and reserve the result counter before sending TM[1,1].
	 */
	static bool prepareAcceptance(const Message& request);

	/**
	 * TC[17,1] Check whether the local application process is alive.
	 */
	void areYouAlive(const Message& request);

	/**
	 * TM[17,2] Send the are-you-alive report to the source of TC[17,1].
	 */
	void areYouAliveReport(const Message& request);

	/**
	 * TC[17,3] Reject the request until the platform has a connection test for the target (6.17.4.2d).
	 */
	void onBoardConnection(const Message& request);

	/**
	 * TM[17,4] Report a successful connection to @p testedId only upon confirmation from the platform.
	 */
	void onBoardConnectionReport(ApplicationProcessId testedId, const Message& request);

	/**
	 * Execute an ST[17] request.
	 */
	void execute(const Message& message);

private:
	/**
	 * Check the destination and request format. Report malformed requests only during execution.
	 */
	static bool accepts(const Message& request, bool reportFailure);
};

#endif // ECSS_SERVICES_TESTSERVICE_HPP
