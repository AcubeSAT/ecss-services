#include "Helpers/NotifyParameter.hpp"
#include "Message.hpp"
#include "catch2/catch_all.hpp"

TEST_CASE("Notify Parameter: Notifier") {
	int counter = 0;

	NotifyParameter<uint32_t> parameter(0);

	SECTION("Notifier not set") {
		parameter.setValueLoudly(1);
		CHECK(counter == 0);
	}

	auto notifier = [&counter](auto) -> auto{
		counter++;
	};
	parameter.setNotifier(notifier);
	CHECK(counter == 1);

	parameter.setValueLoudly(2);
	CHECK(counter == 2);

	parameter.setValueLoudly(2);
	CHECK(counter == 3);

	parameter.unsetNotifier();
	parameter.setValueLoudly(3);
	CHECK(counter == 3);
}

TEST_CASE("Notify Parameter: Messages") {
	constexpr uint32_t initialValue = 0;
	int16_t storage;
	auto notifier = [&storage](auto v) -> auto{
		storage = v;
	};

	NotifyParameter<uint32_t> parameter(initialValue, notifier);

	Message message(0, 0, Message::TC);
	message.appendUint32(184);

	parameter.setValueFromMessage(message);

	CHECK(storage == 184);
}

TEST_CASE("Notify Parameter: Extra functionality") {
	int counter = 0;

	NotifyParameter<uint32_t> parameter(0);
	auto notifier = [&counter](auto) -> auto{
		counter++;
	};

	parameter.setNotifier(notifier);
	CHECK(counter == 1);

	parameter.setNotifier(notifier, false);
	CHECK(counter == 1);

	parameter.notify();
	CHECK(counter == 2);
}

static uint32_t notifiedValue = 0;

static void storeNotifiedValue(const uint32_t& value) {
	notifiedValue = value;
}

TEST_CASE("Notify Parameter: Free function notifier") {
	using Notifier = NotifyParameter<uint32_t>::Notifier;
	constexpr uint32_t initialValue = 1;
	constexpr uint32_t newValue = 2;

	NotifyParameter<uint32_t> parameter(initialValue);
	parameter.setNotifier(Notifier::create<storeNotifiedValue>());
	CHECK(notifiedValue == initialValue);

	NotifyParameter<uint32_t> constructedParameter(initialValue, Notifier::create<storeNotifiedValue>());
	constructedParameter.setValueLoudly(newValue);
	CHECK(notifiedValue == newValue);
}
