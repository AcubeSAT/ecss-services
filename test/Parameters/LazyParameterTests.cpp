#include "../Services/ServiceTests.hpp"
#include "Helpers/LazyParameter.hpp"
#include "Message.hpp"
#include "catch2/catch_all.hpp"

TEST_CASE("Lazy Parameter: Getter") {
	LazyParameter<uint32_t> parameter;
	CHECK(parameter.getValue().has_value() == false);

	auto getter = []() -> auto{
		static uint32_t value = 99100;
		return value++;
	};
	parameter.setGetter(getter);

	CHECK(parameter.getValue().value() == 99100);
	CHECK(parameter.getValue().value() == 99101);
	CHECK(parameter.getValueAsDouble() == 99102);

	parameter.unsetGetter();

	CHECK(parameter.getValue().has_value() == false);
	CHECK(parameter.getValueAsDouble() == 0);
}

TEST_CASE("Lazy Parameter: Messages") {
	constexpr int16_t fallback = -1;
	constexpr int16_t value = 42;
	auto getter = []() -> auto{
		return value;
	};

	LazyParameter<int16_t> parameter(getter, fallback);

	SECTION("Getter works") {
		Message message(0, 0, Message::TC);
		parameter.appendValueToMessage(message);

		CHECK(message.dataSize == 2);
		CHECK(message.readSint16() == value);
		CHECK(ServiceTests::hasNoErrors());
	}

	SECTION("Getter broken") {
		parameter.unsetGetter();

		Message message(0, 0, Message::TC);
		parameter.appendValueToMessage(message);

		CHECK(message.dataSize == 2);
		CHECK(message.readSint16() == fallback);
		CHECK(ServiceTests::thrownError(ErrorHandler::ParameterValueMissing));
	}

	SECTION("Attempt to write") {
		Message message(0, 0, Message::TC);
		message.appendSint16(99);
		message.appendSint16(100);

		parameter.setValueFromMessage(message);
		CHECK(ServiceTests::thrownError(ErrorHandler::ParameterReadOnly));

		// Make sure that the appropriate amount of bytes has been skipped
		CHECK(message.readSint16() == 100);
	}
}

TEST_CASE("Lazy Parameter: Enumerated and negative float values") {
	enum class ScopedEnum : int16_t { NegativeValue = -3, Value = 2 };
	auto getEnumValue = []() -> auto{ return ScopedEnum::Value; };

	LazyParameter<ScopedEnum> enumParameter(ScopedEnum::NegativeValue);
	ParameterBase& enumBase = enumParameter;

	CHECK(enumBase.getValueAsDouble() == -3);
	CHECK(enumBase.getValueAsUint64() == static_cast<uint64_t>(-3));

	enumParameter.setGetter(getEnumValue);

	CHECK(enumBase.getValueAsDouble() == 2);
	CHECK(enumBase.getValueAsUint64() == 2);

	LazyParameter<ScopedEnum> enumParameterWithoutFallback(getEnumValue);
	LazyParameter<ScopedEnum> enumParameterWithoutGetter;

	CHECK(enumParameterWithoutFallback.getValueAsDouble() == 2);
	CHECK(enumParameterWithoutGetter.getValueAsDouble() == 0);

	constexpr float negativeFloat = -12.5F;
	auto getNegativeFloat = []() -> auto{ return negativeFloat; };
	LazyParameter<float> floatParameter(getNegativeFloat);
	ParameterBase& floatBase = floatParameter;

	CHECK(floatBase.getValueAsUint64() == static_cast<uint64_t>(-12));
}

TEST_CASE("Lazy Parameter: Complex Types") {
	using namespace Time;

	LazyParameter<Time::DefaultCUC> parameter(Time::DefaultCUC(100_t));

	SECTION("Default value") {
		CHECK(parameter.getValue().has_value() == false);
	}

	SECTION("Set value") {
		auto getter = []() -> Time::DefaultCUC {
			return Time::DefaultCUC(200_t);
		};
		parameter.setGetter(getter);

		CHECK(parameter.getValue().value() == Time::DefaultCUC{200_t});
		CHECK(std::isnan(parameter.getValueAsDouble()));
	}

	SECTION("Numeric conversions don't call the getter") {
		constexpr uint64_t nonNumericValueAsUint64 = 0;
		bool getterCalled = false;
		auto getter = [&getterCalled]() -> Time::DefaultCUC {
			getterCalled = true;
			return Time::DefaultCUC{};
		};
		parameter.setGetter(getter);
		ParameterBase& base = parameter;

		CHECK(std::isnan(base.getValueAsDouble()));
		CHECK(base.getValueAsUint64() == nonNumericValueAsUint64);
		CHECK_FALSE(getterCalled);
	}
}

static constexpr uint16_t FreeFunctionValue = 7;

static uint16_t getFreeFunctionValue() {
	return FreeFunctionValue;
}

TEST_CASE("Lazy Parameter: Free function getter") {
	using Getter = LazyParameter<uint16_t>::Getter;

	LazyParameter<uint16_t> constructedParameter(Getter::create<getFreeFunctionValue>());
	LazyParameter<uint16_t> parameter;
	parameter.setGetter(Getter::create<getFreeFunctionValue>());

	CHECK(constructedParameter.getValue().value() == FreeFunctionValue);
	CHECK(parameter.getValue().value() == FreeFunctionValue);
}
