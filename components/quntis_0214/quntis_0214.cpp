#include "quntis_0214.h"
#include "esphome/core/helpers.h"
#include "esphome/core/log.h"

namespace esphome::quntis_0214 {

static const char *const TAG = "quntis_0214";

// nRF24L01+ registers and commands.
static const uint8_t R_REGISTER = 0x00;
static const uint8_t W_REGISTER = 0x20;
static const uint8_t R_RX_PAYLOAD = 0x61;
static const uint8_t W_TX_PAYLOAD = 0xA0;
static const uint8_t FLUSH_TX = 0xE1;
static const uint8_t FLUSH_RX = 0xE2;
static const uint8_t NOP = 0xFF;

static const uint8_t REG_CONFIG = 0x00;
static const uint8_t REG_EN_AA = 0x01;
static const uint8_t REG_EN_RXADDR = 0x02;
static const uint8_t REG_SETUP_AW = 0x03;
static const uint8_t REG_SETUP_RETR = 0x04;
static const uint8_t REG_RF_CH = 0x05;
static const uint8_t REG_RF_SETUP = 0x06;
static const uint8_t REG_STATUS = 0x07;
static const uint8_t REG_RX_ADDR_P1 = 0x0B;
static const uint8_t REG_TX_ADDR = 0x10;
static const uint8_t REG_RX_PW_P1 = 0x12;
static const uint8_t REG_FIFO_STATUS = 0x17;
static const uint8_t REG_DYNPD = 0x1C;
static const uint8_t REG_FEATURE = 0x1D;

static const uint8_t CONFIG_PWR_UP = 0x02;
static const uint8_t CONFIG_PRIM_RX = 0x01;
static const uint8_t STATUS_RX_DR = 0x40;
static const uint8_t STATUS_TX_DS = 0x20;
static const uint8_t STATUS_CLEAR = 0x70;
static const uint8_t FIFO_RX_EMPTY = 0x01;

static const uint32_t TX_GAP_MS = 4;
static const uint32_t CHECK_INTERVAL_MS = 10000;

uint8_t Quntis0214::command_(uint8_t command) {
  this->enable();
  uint8_t status = this->transfer_byte(command);
  this->disable();
  return status;
}

uint8_t Quntis0214::read_register_(uint8_t reg) {
  this->enable();
  this->transfer_byte(R_REGISTER | reg);
  uint8_t value = this->transfer_byte(NOP);
  this->disable();
  return value;
}

void Quntis0214::write_register_(uint8_t reg, uint8_t value) {
  this->enable();
  this->transfer_byte(W_REGISTER | reg);
  this->transfer_byte(value);
  this->disable();
}

void Quntis0214::write_register_(uint8_t reg, const uint8_t *data, uint8_t length) {
  this->enable();
  this->transfer_byte(W_REGISTER | reg);
  for (uint8_t i = 0; i < length; i++)
    this->transfer_byte(data[i]);
  this->disable();
}

bool Quntis0214::configure_radio_() {
  this->ce_pin_->digital_write(false);
  this->write_register_(REG_CONFIG, 0x00);  // power down, nRF24 CRC off
  this->write_register_(REG_EN_AA, 0x00);
  this->write_register_(REG_EN_RXADDR, 0x02);  // pipe 1 only
  this->write_register_(REG_SETUP_AW, 0x01);   // 3-byte address: the XN297 sync
  this->write_register_(REG_SETUP_RETR, 0x00);
  this->write_register_(REG_RF_CH, this->channel_);
  this->write_register_(REG_RF_SETUP, 0x06);  // 1 Mbps, 0 dBm
  this->write_register_(REG_RX_ADDR_P1, protocol::SYNC, 3);
  this->write_register_(REG_TX_ADDR, protocol::SYNC, 3);
  this->write_register_(REG_RX_PW_P1, protocol::PACKET_LENGTH);
  this->write_register_(REG_DYNPD, 0x00);
  this->write_register_(REG_FEATURE, 0x00);
  this->command_(FLUSH_TX);
  this->command_(FLUSH_RX);
  this->write_register_(REG_STATUS, STATUS_CLEAR);
  // Read back two registers: they only match if SPI and power are right.
  return this->read_register_(REG_RF_CH) == this->channel_ && this->read_register_(REG_SETUP_AW) == 0x01;
}

void Quntis0214::start_listening_() {
  this->ce_pin_->digital_write(false);
  this->write_register_(REG_CONFIG, CONFIG_PWR_UP | CONFIG_PRIM_RX);
  this->write_register_(REG_STATUS, STATUS_CLEAR);
  this->command_(FLUSH_RX);
  this->ce_pin_->digital_write(true);
}

void Quntis0214::setup() {
  this->ce_pin_->setup();
  this->ce_pin_->digital_write(false);
  this->spi_setup();
  delay(5);
  this->radio_ok_ = this->configure_radio_();
  if (!this->radio_ok_) {
    ESP_LOGE(TAG, "nRF24L01 does not answer. Check the wiring and the 3.3 V supply");
    return;
  }
  this->counter_ = random_uint32() & 0xFF;
  this->start_listening_();
}

void Quntis0214::dump_config() {
  ESP_LOGCONFIG(TAG, "Quntis LI-HY-0214:");
  LOG_PIN("  CE pin: ", this->ce_pin_);
  LOG_PIN("  CS pin: ", this->cs_);
  ESP_LOGCONFIG(TAG, "  Channel: %u (%u MHz)", this->channel_, 2400 + this->channel_);
  if (!this->paired_) {
    ESP_LOGCONFIG(TAG, "  Address and remote id: not set. Press a button on the remote to log them");
  } else {
    ESP_LOGCONFIG(TAG, "  Address: %02X %02X %02X %02X %02X", this->address_[0], this->address_[1],
                  this->address_[2], this->address_[3], this->address_[4]);
    ESP_LOGCONFIG(TAG, "  Remote id: %02X %02X %02X %02X", this->remote_id_[0], this->remote_id_[1],
                  this->remote_id_[2], this->remote_id_[3]);
  }
  ESP_LOGCONFIG(TAG, "  Repeats: %u", this->repeats_);
  ESP_LOGCONFIG(TAG, "  Radio: %s", this->radio_ok_ ? "OK" : "NOT FOUND");
}

void Quntis0214::loop() {
  uint32_t now = millis();
  if (now - this->last_check_ > CHECK_INTERVAL_MS && this->tx_remaining_ == 0) {
    this->last_check_ = now;
    bool ok = this->read_register_(REG_RF_CH) == this->channel_;
    if (!ok || !this->radio_ok_) {
      // Loose wire or late power: set the radio up again.
      this->radio_ok_ = this->configure_radio_();
      if (this->radio_ok_) {
        ESP_LOGI(TAG, "nRF24L01 is back");
        this->start_listening_();
      } else {
        ESP_LOGW(TAG, "nRF24L01 does not answer");
      }
    }
  }
  if (!this->radio_ok_)
    return;
  if (this->tx_remaining_ > 0) {
    if (now - this->last_tx_ >= TX_GAP_MS)
      this->transmit_one_();
    return;
  }
  this->receive_();
}

void Quntis0214::queue_send_() {
  if (!this->paired_) {
    ESP_LOGW(TAG, "Cannot send: set address and remote_id first");
    return;
  }
  uint8_t data[10];
  for (uint8_t i = 0; i < 4; i++)
    data[i] = this->remote_id_[i];
  data[protocol::D_COMMAND] = protocol::COMMAND;
  data[protocol::D_BRIGHTNESS] = this->brightness_;
  data[protocol::D_COLOR_TEMP] = this->color_temp_;
  data[protocol::D_BACKLIGHT] = this->backlight_byte_;
  data[protocol::D_MODE] = this->mode_;
  data[protocol::D_COUNTER] = ++this->counter_;
  protocol::encode(this->address_, data, this->tx_packet_);
  ESP_LOGD(TAG, "Send: brightness %02X, color temp %02X, backlight %02X, counter %02X", this->brightness_,
           this->color_temp_, this->backlight_byte_, this->counter_);
  if (this->tx_remaining_ == 0) {
    // Switch from receive to transmit.
    this->ce_pin_->digital_write(false);
    this->write_register_(REG_CONFIG, CONFIG_PWR_UP);
    this->command_(FLUSH_TX);
    this->write_register_(REG_STATUS, STATUS_CLEAR);
    this->last_tx_ = millis() - TX_GAP_MS;
  }
  this->tx_remaining_ = this->repeats_;
}

void Quntis0214::transmit_one_() {
  this->enable();
  this->transfer_byte(W_TX_PAYLOAD);
  for (uint8_t i = 0; i < protocol::PACKET_LENGTH; i++)
    this->transfer_byte(this->tx_packet_[i]);
  this->disable();
  this->ce_pin_->digital_write(true);
  delayMicroseconds(15);
  this->ce_pin_->digital_write(false);
  // About 130 us to settle and 200 us on air at 1 Mbps.
  uint32_t start = micros();
  while (!(this->command_(NOP) & STATUS_TX_DS) && micros() - start < 2000) {
  }
  this->write_register_(REG_STATUS, STATUS_CLEAR);
  this->command_(FLUSH_TX);
  this->last_tx_ = millis();
  if (--this->tx_remaining_ == 0)
    this->start_listening_();
}

void Quntis0214::receive_() {
  if (this->read_register_(REG_FIFO_STATUS) & FIFO_RX_EMPTY)
    return;
  uint8_t packet[protocol::PACKET_LENGTH];
  this->enable();
  this->transfer_byte(R_RX_PAYLOAD);
  for (uint8_t i = 0; i < protocol::PACKET_LENGTH; i++)
    packet[i] = this->transfer_byte(NOP);
  this->disable();
  this->write_register_(REG_STATUS, STATUS_RX_DR);

  uint8_t data[protocol::DATA_LENGTH];
  if (!protocol::decode(packet, data))
    return;
  if (!this->paired_) {
    if (data[protocol::D_COUNTER] != this->last_rx_counter_) {
      this->last_rx_counter_ = data[protocol::D_COUNTER];
      ESP_LOGI(TAG, "Remote heard. Add to your YAML: address: [0x%02X, 0x%02X, 0x%02X, 0x%02X, 0x%02X], "
               "remote_id: [0x%02X, 0x%02X, 0x%02X, 0x%02X]",
               packet[0], packet[1], packet[2], packet[3], packet[4], data[0], data[1], data[2], data[3]);
    }
    return;
  }
  for (uint8_t i = 0; i < 5; i++)
    if (packet[i] != this->address_[i])
      return;
  for (uint8_t i = 0; i < 4; i++)
    if (data[i] != this->remote_id_[i])
      return;
  // The remote repeats each press about 12 times with the same counter.
  if (data[protocol::D_COUNTER] == this->last_rx_counter_)
    return;
  this->last_rx_counter_ = data[protocol::D_COUNTER];
  this->counter_ = data[protocol::D_COUNTER];
  this->mode_ = data[protocol::D_MODE];
  this->brightness_ = data[protocol::D_BRIGHTNESS];
  this->color_temp_ = data[protocol::D_COLOR_TEMP];
  this->backlight_byte_ = data[protocol::D_BACKLIGHT];
  ESP_LOGD(TAG, "Remote: brightness %02X, color temp %02X, backlight %02X, counter %02X", this->brightness_,
           this->color_temp_, this->backlight_byte_, this->counter_);
  if (this->light_ != nullptr)
    this->light_->publish_remote(this->brightness_, this->color_temp_);
  if (this->backlight_ != nullptr)
    this->backlight_->publish_remote(this->backlight_byte_ != protocol::BACKLIGHT_OFF);
}

void Quntis0214::update_main(uint8_t brightness, uint8_t color_temp, bool send) {
  bool changed = brightness != this->brightness_ ||
                 (brightness != 0 && std::abs(int(color_temp) - int(this->color_temp_)) > 1);
  this->brightness_ = brightness;
  if (brightness != 0)
    this->color_temp_ = color_temp;
  if (send && changed && this->radio_ok_)
    this->queue_send_();
}

void Quntis0214::update_backlight(bool on, bool send) {
  uint8_t value = on ? protocol::BACKLIGHT_ON : protocol::BACKLIGHT_OFF;
  bool changed = value != this->backlight_byte_;
  this->backlight_byte_ = value;
  if (send && changed && this->radio_ok_)
    this->queue_send_();
}

light::LightTraits Quntis0214Light::get_traits() {
  auto traits = light::LightTraits();
  traits.set_supported_color_modes({light::ColorMode::COLOR_TEMPERATURE});
  traits.set_min_mireds(1000000.0f / protocol::PRESET_KELVIN[3]);  // 6500 K
  traits.set_max_mireds(1000000.0f / protocol::PRESET_KELVIN[0]);  // 3000 K
  return traits;
}

void Quntis0214Light::write_state(light::LightState *state) {
  const auto &values = state->current_values;
  uint8_t brightness = values.is_on() ? protocol::level_to_byte(values.get_brightness()) : 0;
  float mireds = values.get_color_temperature();
  uint8_t color_temp = mireds > 0 ? protocol::kelvin_to_byte(1000000.0f / mireds) : this->parent_->color_temp();
  // The first call is the restored state at boot: remember it, do not send.
  this->parent_->update_main(brightness, color_temp, this->restored_);
  this->restored_ = true;
}

void Quntis0214Light::publish_remote(uint8_t brightness, uint8_t color_temp) {
  if (this->state_ == nullptr)
    return;
  auto call = this->state_->make_call();
  call.set_transition_length(0);
  if (brightness == 0) {
    call.set_state(false);
  } else {
    call.set_state(true);
    call.set_brightness(protocol::byte_to_level(brightness));
    call.set_color_temperature(1000000.0f / protocol::byte_to_kelvin(color_temp));
  }
  call.perform();
}

void Quntis0214Backlight::setup() {
  // Restore the last state at boot without sending it to the lamp.
  auto initial = this->get_initial_state_with_restore_mode();
  if (initial.has_value()) {
    this->parent_->update_backlight(*initial, false);
    this->publish_state(*initial);
  }
}

void Quntis0214Backlight::write_state(bool state) {
  this->parent_->update_backlight(state, true);
  this->publish_state(state);
}

}  // namespace esphome::quntis_0214
