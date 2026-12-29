#if !defined(COMMUNICATION_H)
#define COMMUNICATION_H
#include <chrono>
#include <cstdint>
#include <list>
#include <string>
#include <vector>

#include "esphome.h"
#include "mapper.h"
#include "property.h"
#include "type.h"

using CANId = std::uint16_t;

struct CanMember {
    CANId canId;
    std::string name;
    bool operator<(const CanMember& other) const { return canId < other.canId; }
    std::uint16_t getWriteId() const { return (((canId & 0x7c0) << 5U) + (canId & 0x3f)); }
    std::uint16_t getReadId() const { return getWriteId() | 0x100; }
    std::uint16_t getResponseId() const { return getWriteId() | 0x200; }
};

static const CanMember ESPClient{ESPCLIENT_ID, "ESPClient"};
static const CanMember Manager{MANAGER_ID, "Manager"};
static const CanMember Kessel{KESSEL_ID, "Kessel"};
static const CanMember Heizmodul{0x500, "Heizmodul"};
static const CanMember IWS{0x514, "IWS"};
static const CanMember Display{0x100, "Display"};
static const CanMember HK1{HK1_ID, "HK1"};
static const CanMember FET{FET_ID, "FET"};
static const CanMember MFG{MUFG_ID, "MFG"};
static const CanMember WPM{WPM_ID, "WPM"};

static const std::vector<std::reference_wrapper<const CanMember>> canMembers{Kessel, Heizmodul, IWS, Display, HK1,
                                                                             Manager, ESPClient, FET, MFG, WPM};

using Request = std::pair<const CanMember, const Property>;
struct ConditionalRequest {
    ConditionalRequest(Request request) : _request(request) {};
    ConditionalRequest(Request request, std::function<bool()> condition)
        : _request(request), _condition(std::move(condition)) {};

    Request _request;
    std::function<bool()> _condition = []() {
        return true;
    };
};

static std::list<ConditionalRequest> conditionalRequests;

struct Transmission {
    Request request;
    std::uint16_t value;
};

static std::list<Transmission> transmissions;

/**
 * @brief Tries to find the CANMember with the given CANId.
 *
 * @param The CANId to look up.
 * @return A reference to the CANMember wrapped in an optional.
 */
std::optional<std::reference_wrapper<const CanMember>> getCanMemberByCanId(CANId canId) {
    const auto it = std::find_if(canMembers.cbegin(), canMembers.cend(),
                                 [canId](const auto& member) { return member.get().canId == canId; });
    if (it != canMembers.cend()) {
        return it->get();
    }
    return std::nullopt;
}

enum class MessageType : std::uint8_t { Write, Read, Response };

constexpr MessageType getMessageType(const std::uint16_t id) {
    if (id & 0x200) {
        return MessageType::Response;
    }
    if (id & 0x100) {
        return MessageType::Read;
    }
    return MessageType::Write;
}

/**
 * @brief Checks if the message is a request, sent by another CAN participant.
 */
bool isRequest(const std::vector<std::uint8_t>& msg) {
    const auto id{static_cast<std::uint16_t>(msg[1U] | (msg[0U] << 8U))};
    return getMessageType(id) == MessageType::Read;
}

/**
 * @brief Checks if the message is a response to a previously sent request. Responses contain the actual sensor value.
 */
bool isResponse(const std::vector<std::uint8_t>& msg) {
    const auto id{static_cast<std::uint16_t>(msg[1U] | (msg[0U] << 8U))};
    return getMessageType(id) == MessageType::Response;
}

bool isResponseTo(const std::vector<std::uint8_t>& msg, const CanMember& member) {
    if (msg.size() < 7U || !isResponse(msg)) {
        return false;
    }
    const auto payloadId{static_cast<std::uint16_t>(((msg[0U] & 0xfc) << 3U) | (msg[1U] & 0x3f))};
    return payloadId == member.canId;
}

/**
 * @brief Puts a request towards the \c member for the given \c property in the request queue.
 *        This will effectively prevent that requests are all sent at the same time, which might
 *        cause issues. The list of requests is processed one element at a time and according to the interval set in the
 *        common.yaml
 */
void queueRequest(const CanMember& member, const Property& property) {
    ESP_LOGI("QUEUE", "Requesting data from %s for %s", member.name.c_str(), std::string(property.name).c_str());
    conditionalRequests.emplace_back(std::make_pair(member, property));
}

/**
 * @brief Puts a conditional request towards the \c member for the given \c property. The request will be placed once
 *        the \c condition evaluates to true and there are no preceding requests pending. The list of requests is
 *        processed one element at a time and according to the interval set in the common.yaml
 */
void queueConditionalRequest(const CanMember& member, const Property& property, std::function<bool()> condition) {
    ESP_LOGI("QUEUE", "Adding conditional request for data from %s for %s", member.name.c_str(),
             std::string(property.name).c_str());
    conditionalRequests.emplace_back(std::make_pair(member, property), std::move(condition));
}

/**
 * @brief Puts a conditional request towards the \c member for the given \c property. The request will be placed once
 *        the given \c time in seconds has passed and there are no preceding requests pending. The list of requests is
 *        processed one element at a time and according to the interval set in the common.yaml
 */
void scheduleRequest(const CanMember& member, const Property& property, std::chrono::seconds seconds) {
    ESP_LOGI("QUEUE", "Scheduling request for data from %s for %s in %lld seconds", member.name.c_str(),
             std::string(property.name).c_str(), seconds.count());
    conditionalRequests.emplace_back(
        std::make_pair(member, property),
        [t = std::chrono::steady_clock::now() + seconds]() { return t < std::chrono::steady_clock::now(); });
}

void queueTransmission(const CanMember& member, const Property& property, const std::uint16_t value) {
    ESP_LOGI("QUEUE", "Queued %u for %s to %s", static_cast<unsigned>(value),
             std::string(property.name).c_str(), member.name.c_str());
    transmissions.push_back({std::make_pair(member, property), value});
}

/**
 * @brief Attempts to parse the CAN message and extracts the property and the value. The value will
 *        be converted to the correct type automatically, based the type that was defined for this
 *        entity in \c property.h
 */
std::pair<Property, SimpleVariant> processCanMessage(const std::vector<std::uint8_t>& msg, std::uint32_t frameId) {
    Property property{Property::kINDEX_NOT_FOUND};
    std::uint8_t byte1{0U};
    std::uint8_t byte2{0U};

    // Return if the message is too small
    if (msg.size() < 7U) {
        return {Property::kINDEX_NOT_FOUND, {}};
    }

    if (msg[2U] == 0xfa) {
        byte1 = msg[5U];
        byte2 = msg[6U];
        property = static_cast<Property>(msg[4U] | (msg[3U] << 8U));
    } else {
        byte1 = msg[3U];
        byte2 = msg[4U];
        property = static_cast<Property>(msg[2U]);
    }

    const auto value{static_cast<std::uint16_t>((byte1 << 8U) | byte2)};
    const auto payloadId{static_cast<std::uint16_t>(((msg[0U] & 0xfc) << 3) | (msg[1U] & 0x3f))};
    // Identify message type and log accordingly
    if (isRequest(msg)) {
        ESP_LOGD("Communication", "[REQUEST ] frame_id=0x%03X, payload_id=0x%03X, property %s (0x%04X).",
                 static_cast<unsigned>(frameId), static_cast<unsigned>(payloadId), std::string(property.name).c_str(),
                 static_cast<unsigned>(property.id));
        return {Property::kINDEX_NOT_FOUND, value};
    } else if (isResponse(msg)) {
        ESP_LOGI("Communication", "[RESPONSE] frame_id=0x%03X, payload_id=0x%03X, property %s (0x%04X), value: %u.",
                 static_cast<unsigned>(frameId), static_cast<unsigned>(payloadId), std::string(property.name).c_str(),
                 static_cast<unsigned>(property.id), static_cast<unsigned>(value));
    } else {
        ESP_LOGI("Communication", "[OTHER   ] frame_id=0x%03X, payload_id=0x%03X, property %s (0x%04X), value: %u, header=%02X %02X.",
                 static_cast<unsigned>(frameId), static_cast<unsigned>(payloadId), std::string(property.name).c_str(),
                 static_cast<unsigned>(property.id), static_cast<unsigned>(value), static_cast<unsigned>(msg[0U]),
                 static_cast<unsigned>(msg[1U]));
    }
    return {property, GetValueByType(value, property.type)};
}

void requestData(const CanMember& member, const Property& property) {
    const auto use_extended_id{false};  //No use of extended ID
    const std::uint8_t IdByte1{static_cast<std::uint8_t>((member.getReadId() >> 8U) & 0xff)};
    const std::uint8_t IdByte2{static_cast<std::uint8_t>(member.getReadId() & 0xff)};
    const std::uint8_t IndexByte1{static_cast<std::uint8_t>((property >> 8U) & 0xff)};
    const std::uint8_t IndexByte2{static_cast<std::uint8_t>(property & 0xff)};
    std::vector<std::uint8_t> data;

    data.insert(data.end(), {IdByte1, IdByte2, 0xfa, IndexByte1, IndexByte2, 0x00, 0x00});

    id(wp_can).send_data(ESPClient.canId, use_extended_id, data);
}

/**
 * @brief Publishes a new \c value for the given \c property on the CAN bus. The message is sent
 *        with the CAN id of the \c member.
 * @todo  Instead of passing value as std:.uint16_t, pass a SimpleVariant and automatically convert
 *        the type.
 */
void sendData(const CanMember& member, const Property property, const std::uint16_t value) {
    const auto use_extended_id{false};  //No use of extended ID
    const std::uint8_t IdByte1{static_cast<std::uint8_t>((member.getWriteId() >> 8U) & 0xff)};
    const std::uint8_t IdByte2{static_cast<std::uint8_t>(member.getWriteId() & 0xff)};
    const std::uint8_t IndexByte1{static_cast<std::uint8_t>((property >> 8U) & 0xff)};
    const std::uint8_t IndexByte2{static_cast<std::uint8_t>(property & 0xff)};
    const std::uint8_t ValueByte1{static_cast<std::uint8_t>((value >> 8U) & 0xff)};
    const std::uint8_t ValueByte2{static_cast<std::uint8_t>(value & 0xff)};
    std::vector<std::uint8_t> data;

    data.insert(data.end(), {IdByte1, IdByte2, 0xfa, IndexByte1, IndexByte2, ValueByte1, ValueByte2});

    id(wp_can).send_data(ESPClient.canId, use_extended_id, data);
    // Request the value again to make sure the sensor is updated, with a delay of 10s to allow the heatpump to react.
    scheduleRequest(member, property, std::chrono::seconds(10));
}

void processNextTransmission() {
    if (!transmissions.empty()) {
        const auto& transmission = transmissions.front();
        ESP_LOGI("QUEUE", "Sending %u for %s to %s", static_cast<unsigned>(transmission.value),
                 std::string(transmission.request.second.name).c_str(), transmission.request.first.name.c_str());
        sendData(transmission.request.first, transmission.request.second, transmission.value);
        transmissions.pop_front();
    }
}

#endif
