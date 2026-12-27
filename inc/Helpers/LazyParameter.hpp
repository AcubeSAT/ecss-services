#ifndef ECSS_SERVICES_LAZYPARAMETER_HPP
#define ECSS_SERVICES_LAZYPARAMETER_HPP

#include <etl/delegate.h>
#include <etl/optional.h>
#include "Parameter.hpp"

/**
 * A Lazy Parameter is a ParameterService parameter that does not keep a value in
 * memory, but calls an external function to fetch a new value whenever needed.
 *
 * The LazyParameter allows its users to call expensive value-fetching operators
 * ONLY when a value is requested. This prevents having to update a value in
 * memory every so often.
 *
 * This "lazy" fetching is useful when it is expensive (in terms of time, power
 * etc.) to get updated values, e.g. from peripherals or difficult calculations.
 *
 * @warning This class is NOT re-entrant. The developer will have to make sure
 * that only one thread has access to it at a time, otherwise undefined behaviour
 * will occur.
 *
 * @tparam DataType The data type of the parameter's value
 */
template <typename DataType>
class LazyParameter : public ParameterBase {
public:
	/**
	 * The type of the function that returns the current value of this parameter.
	 * The etl::delegate doesn't own the callable it refers to. The callable has to outlive this parameter.
	 */
	using Getter = etl::delegate<DataType()>;

	/**
	 * LazyParameter constructor without a getter function.
	 *
	 * When a getter function is not present, an error may be shown when fetching a value
	 * for the parameter. A @p fallback value will be returned in this case, if needed.
	 * @param fallback
	 */
	explicit LazyParameter(const DataType& fallback = DataType{}) : fallback(fallback) {}

	/**
	 * LazyParameter constructor with a pre-defined getter function
	 * @param getter
	 * @param fallback
	 */
	explicit LazyParameter(Getter getter, const DataType& fallback = DataType{}) : getter(getter), fallback(fallback) {}

	/**
	 * A temporary getter would be destroyed before this parameter calls it.
	 */
	template <typename Callable, typename = std::enable_if_t<std::is_invocable_v<Callable&>>>
	explicit LazyParameter(const Callable&& getter, const DataType& fallback = DataType{}) = delete;

	/**
	 * Set a getter function for this parameter. The getter function is called
	 * whenever a value for this parameter is requested.
	 */
	void setGetter(Getter _getter) {
		LazyParameter::getter = _getter;
	}

	/**
	 * A temporary getter would be destroyed before this parameter calls it.
	 */
	template <typename Callable>
	void setGetter(const Callable&& _getter) = delete;

	/**
	 * Remove the getter function of this parameter.
	 */
	void unsetGetter() {
		getter.clear();
	}

	/**
	 * Get the current value of this parameter, if the getter is defined.
	 *
	 * @note This function may take some time to return a value, since it calls
	 * the "expensive" getter function.
	 */
	etl::optional<DataType> getValue() {
		return getter.call_if();
	}

	inline double getValueAsDouble() override {
		if constexpr (std::is_arithmetic_v<DataType> || std::is_enum_v<DataType>) {
			return toDouble(getValue().value_or(fallback));
		} else {
			return toDouble(fallback);
		}
	}

	inline NumericValue getNumericValue() override {
		if constexpr (std::is_arithmetic_v<DataType> || std::is_enum_v<DataType>) {
			const auto value = getValue().value_or(fallback);
			return {toUint64(value), toDouble(value)};
		} else {
			return {toUint64(fallback), toDouble(fallback)};
		}
	}

	inline void appendValueToMessage(Message& message) override {
		if (getter) {
			message.append<DataType>(getter());
		} else {
			message.append<DataType>(fallback);
			ErrorHandler::reportError(message, ErrorHandler::ParameterValueMissing);
		}
	};

	inline void setValueFromMessage(Message& message) override {
		[[maybe_unused]] auto skippedBytes = message.read<DataType>();
		ErrorHandler::reportError(message, ErrorHandler::ParameterReadOnly);
	};
private:
	Getter getter;
	DataType fallback;
};


#endif //ECSS_SERVICES_LAZYPARAMETER_HPP
