/**
 * @file i_buttons.hpp
 * @brief Hardware-independent user button input port for UI controllers.
 */

#ifndef PLANTER_DOMAIN_PORTS_I_BUTTONS_HPP_
#define PLANTER_DOMAIN_PORTS_I_BUTTONS_HPP_

#include <cstdint>

namespace domain::ports {

/** @brief Physical user buttons on the PlantCare board. */
enum class ButtonId : uint8_t {
    A = 0, /**< UP / Data screen */
    B = 1, /**< DOWN / Details screen */
    C = 2  /**< OK / Hold to exit Settings */
};

/** @brief Abstract debounced button reader interface. */
class IButtons {
public:
protected:
    ~IButtons() = default;

public:

    virtual bool isPressed(ButtonId btn) const = 0;
    virtual bool consumeClick(ButtonId btn) = 0;
    virtual uint32_t measureHoldMs(ButtonId btn, uint32_t max_ms) = 0;
    virtual void waitRelease(ButtonId btn, uint32_t max_ms = 3000u) = 0;
};

} // namespace domain::ports

#endif /* PLANTER_DOMAIN_PORTS_I_BUTTONS_HPP_ */
