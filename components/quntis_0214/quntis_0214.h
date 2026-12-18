#pragma once

#include "esphome/core/component.h"
#include "esphome/core/hal.h"
#include "esphome/components/spi/spi.h"
#include "esphome/components/light/light_output.h"
#include "esphome/components/light/light_state.h"
#include "esphome/components/switch/switch.h"
#include "protocol.h"

namespace esphome::quntis_0214 {

class Quntis0214Light;
class Quntis0214Backlight;

// Talks to the lamp with an nRF24L01+ on the ESPHome SPI bus (works on ESP-IDF, no Arduino).
// Sends the full lamp state on each change, and listens to the original remote so that
// Home Assistant follows its presses.
class Quntis0214 : public Component,
                   public spi::SPIDevice<spi::BIT_ORDER_MSB_FIRST, spi::CLOCK_POLARITY_LOW, spi::CLOCK_PHASE_LEADING,
                                         spi::DATA_RATE_4MHZ> {
 public:
  void setup() override;
  void loop() override;
  void dump_config() override;
  float get_setup_priority() const override { return setup_priority::DATA; }

  void set_ce_pin(GPIOPin *pin) { this->ce_pin_ = pin; }
  void set_channel(uint8_t channel) { this->channel_ = channel; }
  void set_repeats(uint8_t repeats) { this->repeats_ = repeats; }
  void set_address(uint8_t a0, uint8_t a1, uint8_t a2, uint8_t a3, uint8_t a4) {
    this->address_[0] = a0; this->address_[1] = a1; this->address_[2] = a2;
    this->address_[3] = a3; this->address_[4] = a4;
    this->paired_ = true;
  }
  void set_remote_id(uint8_t i0, uint8_t i1, uint8_t i2, uint8_t i3) {
    this->remote_id_[0] = i0; this->remote_id_[1] = i1; this->remote_id_[2] = i2; this->remote_id_[3] = i3;
  }
  void set_light(Quntis0214Light *light) { this->light_ = light; }
  void set_backlight(Quntis0214Backlight *backlight) { this->backlight_ = backlight; }

  // Called by the entities. Sends only if the state really changes.
  void update_main(uint8_t brightness, uint8_t color_temp, bool send);
  void update_backlight(bool on, bool send);

  uint8_t brightness() const { return this->brightness_; }
  uint8_t color_temp() const { return this->color_temp_; }

 protected:
  uint8_t read_register_(uint8_t reg);
  void write_register_(uint8_t reg, uint8_t value);
  void write_register_(uint8_t reg, const uint8_t *data, uint8_t length);
  uint8_t command_(uint8_t command);
  bool configure_radio_();
  void start_listening_();
  void transmit_one_();
  void receive_();
  void queue_send_();

  GPIOPin *ce_pin_{nullptr};
  uint8_t channel_{80};
  uint8_t repeats_{20};
  // Without an address and remote id the component only listens and logs the remotes it hears.
  bool paired_{false};
  uint8_t address_[5]{};
  uint8_t remote_id_[4]{};
  Quntis0214Light *light_{nullptr};
  Quntis0214Backlight *backlight_{nullptr};

  bool radio_ok_{false};
  uint32_t last_check_{0};

  // Lamp state as last sent or heard.
  uint8_t brightness_{0};
  uint8_t color_temp_{0x47};
  uint8_t backlight_byte_{protocol::BACKLIGHT_OFF};
  uint8_t mode_{0x01};
  uint8_t counter_{0};
  int16_t last_rx_counter_{-1};

  uint8_t tx_packet_[protocol::PACKET_LENGTH]{};
  uint8_t tx_remaining_{0};
  uint32_t last_tx_{0};
};

class Quntis0214Light : public light::LightOutput {
 public:
  void set_parent(Quntis0214 *parent) { this->parent_ = parent; }
  light::LightTraits get_traits() override;
  void setup_state(light::LightState *state) override { this->state_ = state; }
  void write_state(light::LightState *state) override;
  // Shows a state heard from the remote in Home Assistant.
  void publish_remote(uint8_t brightness, uint8_t color_temp);

 protected:
  Quntis0214 *parent_{nullptr};
  light::LightState *state_{nullptr};
  bool restored_{false};
};

class Quntis0214Backlight : public switch_::Switch, public Component {
 public:
  void set_parent(Quntis0214 *parent) { this->parent_ = parent; }
  void setup() override;
  float get_setup_priority() const override { return setup_priority::DATA - 1.0f; }
  void publish_remote(bool on) { this->publish_state(on); }

 protected:
  void write_state(bool state) override;
  Quntis0214 *parent_{nullptr};
};

}  // namespace esphome::quntis_0214
