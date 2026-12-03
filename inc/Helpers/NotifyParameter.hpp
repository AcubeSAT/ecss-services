#ifndef ECSS_SERVICES_NOTIFYPARAMETER_HPP
#define ECSS_SERVICES_NOTIFYPARAMETER_HPP

#include <etl/delegate.h>
#include "Parameter.hpp"

/**
 * A Notifying parameter will call a function whenever its value is written to.
 *
 * This is useful for updating the state of things when a parameter is changed,
 * for example to disable/enable peripherals, to make configuration changes etc.
 *
 * @warning Calling NotifyParameter::setValue will *not* call the notifier
 * function. You should use setValueLoudly for this purpose instead.
 *
 * @tparam DataType The data type of the parameter's value
 */
template <typename DataType>
class NotifyParameter : public Parameter<DataType> {
public:
	/**
	 * The type of the function that is called with the value of this parameter.
	 * The etl::delegate doesn't own the callable it refers to. The callable has to outlive this parameter.
	 */
	using Notifier = etl::delegate<void(const DataType&)>;
	using Parent = Parameter<DataType>;

	/**
	 * Constructor without a notifier function. Nothing will then happen when the parameter is updated.
	 */
	explicit NotifyParameter(DataType initialValue) : Parent(initialValue) {}

	/**
	 * Constructor with a default notifier function.
	 */
	NotifyParameter(DataType initialValue, Notifier notifier) : Parent(initialValue), notifier(notifier) {}

	/**
	 * A temporary notifier would be destroyed before this parameter calls it.
	 */
	template <typename Callable>
	NotifyParameter(DataType initialValue, const Callable&& notifier) = delete;

	/**
	 * Same as Parameter::setValue(), but also calls the NotifyParameter::notifier function, if it
	 * exists.
	 */
	inline void setValueLoudly(DataType value) {
		Parent::setValue(value);
		notify();
	}

	/**
	 * Call the notifier if it exists, without updating the value
	 */
	inline void notify() {
		notifier.call_if(Parent::currentValue);
	}

	inline void setValueFromMessage(Message& message) override {
		Parent::setValueFromMessage(message);
		notify();
	}

	/**
	 * Set the notifier function, to be called whenever the value of this parameter is updated.
	 *
	 * @note This function will be called even when a _parameter update_ command is received, but the
	 * new value is the same as the previous one. This is done so that there is an option to repair
	 * systems with a weird or unknown state.
	 * @param call Whether to also call the notifier function immediately, to ensure that a change is
	 * made.
	 */
	void setNotifier(Notifier _notifier, bool call = true) {
		notifier = _notifier;

		if (call) {
			notify();
		}
	}

	/**
	 * A temporary notifier would be destroyed before this parameter calls it.
	 */
	template <typename Callable>
	void setNotifier(const Callable&& _notifier, bool call = true) = delete;

	/**
	 * Unset the notifier function, so that nothing is called when the value of this function is updated.
	 */
	void unsetNotifier() {
		notifier.clear();
	}

private:
	Notifier notifier;
};


#endif //ECSS_SERVICES_NOTIFYPARAMETER_HPP
