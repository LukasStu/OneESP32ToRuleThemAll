#include <cassert>
#include <cstdint>

#define ESPCLIENT_ID 0x6a2
#define MANAGER_ID 0x480
#define KESSEL_ID 0x180
#define HK1_ID 0x301
#define FET_ID 0x301
#define MUFG_ID 0x700
#define WPM_ID 0x480

#include "property.h"
#include "communication.h"

static_assert(getMessageType(0xc101) == MessageType::Read);
static_assert(getMessageType(0xc001) == MessageType::Write);
static_assert(getMessageType(0xc201) == MessageType::Response);
static_assert(getMessageType(0xc301) == MessageType::Response);

int main() {
    const std::vector<std::uint8_t> request{0xc1, 0x01, 0x11, 0x00, 0x00, 0x00, 0x00};
    assert(isRequest(request));
    assert(!isResponse(request));
    assert(processCanMessage(request, 0x301).first.id == Property::kINDEX_NOT_FOUND.id);

    assert(getCanMemberByCanId(0x514).has_value());
    assert(getCanMemberByCanId(Display.canId).has_value());
    requestData(IWS, Property::kEL_AUFNAHMELEISTUNG_HEIZ_TAG_WH);
    assert(test_canbus.sent_data.back() == (std::vector<std::uint8_t>{0xa1, 0x14, 0xfa, 0x09, 0x1e, 0x00, 0x00}));
    test_canbus.sent_data.clear();
    const std::vector<std::uint8_t> energyResponse{0xd2, 0x22, 0xfa, 0x09, 0x1e, 0x01, 0xdd};
    const std::vector<std::uint8_t> displayResponse{0x22, 0x00, 0xfa, 0x09, 0x1e, 0x01, 0xdd};
    assert(isResponseTo(energyResponse, ESPClient));
    assert(!isResponseTo(displayResponse, ESPClient));
    assert(isResponseTo(displayResponse, Display));
    assert(!isResponseTo(request, ESPClient));
    assert(!isResponseTo({}, ESPClient));

    const std::vector<std::uint8_t> iwsReturn{0xd2, 0x22, 0xfa, 0x00, 0x16, 0x00, 0xf1};
    const std::vector<std::uint8_t> iwsFlow{0xd2, 0x22, 0xfa, 0x01, 0xd6, 0x01, 0x3f};
    const auto [returnProperty, returnValue] = processCanMessage(iwsReturn, Heizmodul.canId);
    const auto [flowProperty, flowValue] = processCanMessage(iwsFlow, IWS.canId);
    assert(returnProperty.id == Property::kRUECKLAUFTEMP_IWS.id);
    assert(returnValue.get<float>() == 24.1f);
    assert(flowProperty.id == Property::kVORLAUFTEMP_IWS.id);
    assert(flowValue.get<float>() == 31.9f);
    requestData(IWS, Property::kRUECKLAUFTEMP_IWS);
    assert(test_canbus.sent_data.back() == (std::vector<std::uint8_t>{0xa1, 0x14, 0xfa, 0x00, 0x16, 0x00, 0x00}));
    test_canbus.sent_data.clear();
    requestData(IWS, Property::kVORLAUFTEMP_IWS);
    assert(test_canbus.sent_data.back() == (std::vector<std::uint8_t>{0xa1, 0x14, 0xfa, 0x01, 0xd6, 0x00, 0x00}));
    test_canbus.sent_data.clear();

    const std::vector<std::uint8_t> temperature{0xc0, 0x01, 0x11, 0x00, 0xe6, 0x00, 0x00};
    const auto [property, value] = processCanMessage(temperature, 0x301);
    assert(property.id == Property::kRAUMISTTEMP.id);
    assert(value.get<float>() == 23.0f);

    const std::vector<std::uint8_t> roomInfluence{0xc0, 0x01, 0xfa, 0x01, 0x0f, 0x04, 0x00};
    const auto [roomInfluenceProperty, roomInfluenceValue] = processCanMessage(roomInfluence, 0x301);
    assert(roomInfluenceProperty.id == Property::kRAUMEINFLUSS.id);
    assert(roomInfluenceValue.get<float>() == 4.0f);
    const std::vector<std::uint8_t> roomInfluenceTwenty{0xc0, 0x01, 0xfa, 0x01, 0x0f, 0x14, 0x00};
    assert(processCanMessage(roomInfluenceTwenty, 0x301).second.get<float>() == 20.0f);

    const std::vector<std::uint8_t> designTemperature{0x22, 0x00, 0xfa, 0x06, 0x65, 0xff, 0xb9};
    const std::vector<std::uint8_t> heatDemand{0x22, 0x00, 0xfa, 0x06, 0x66, 0x00, 0x40};
    assert(processCanMessage(designTemperature, Kessel.canId).second.get<float>() == -7.1f);
    assert(processCanMessage(heatDemand, Kessel.canId).second.get<float>() == 6.4f);

    const std::vector<std::uint8_t> zero{0xc0, 0x01, 0x11, 0x00, 0x00, 0x00, 0x00};
    const auto [zeroProperty, zeroValue] = processCanMessage(zero, 0x301);
    assert(zeroProperty.id == Property::kRAUMISTTEMP.id);
    assert(zeroValue.get<float>() == 0.0f);

    const std::vector<std::uint8_t> response{0xc2, 0x01, 0x11, 0x00, 0xe6, 0x00, 0x00};
    assert(isResponse(response));
    assert(!isRequest(response));
    assert(processCanMessage(response, 0x601).first.id == Property::kRAUMISTTEMP.id);

    const std::vector<std::uint8_t> responseWithBothBits{0xc3, 0x01, 0x11, 0x00, 0xe6, 0x00, 0x00};
    assert(isResponse(responseWithBothBits));
    assert(!isRequest(responseWithBothBits));

    const std::vector<std::uint8_t> statusResponse{0xd2, 0x22, 0xfa, 0x4e, 0x5e, 0x08, 0x00};
    const auto [statusProperty, statusValue] = processCanMessage(statusResponse, 0x480);
    assert(statusProperty.id == Property::kSTATUS_4E5E.id);
    assert(statusValue.get<float>() == 2048.0f);

    const std::vector<std::uint8_t> unavailableStatus{0xd2, 0x22, 0xfa, 0x4e, 0x5e, 0x80, 0x00};
    assert(processCanMessage(unavailableStatus, 0x480).second.get<float>() == 32768.0f);

    const std::vector<std::uint8_t> operatingStatusBroadcast{0x20, 0x00, 0xfa, 0x4e, 0x6a, 0x00, 0x40};
    const auto [operatingStatusProperty, operatingStatusValue] = processCanMessage(operatingStatusBroadcast, 0x480);
    assert(operatingStatusProperty.id == Property::kSTATUS_4E6A.id);
    assert(operatingStatusValue.get<float>() == 64.0f);

    const std::vector<std::uint8_t> pumpStatusOff{0x60, 0x79, 0xfa, 0x01, 0xd2, 0x02, 0x00};
    const std::vector<std::uint8_t> pumpStatusOn{0x60, 0x79, 0xfa, 0x01, 0xd2, 0x02, 0x01};
    const auto [pumpProperty, pumpValue] = processCanMessage(pumpStatusOff, Kessel.canId);
    assert(pumpProperty.id == Property::kSTATUS_01D2.id);
    assert((pumpValue.get<std::uint16_t>() & 0x0001U) == 0U);
    assert((processCanMessage(pumpStatusOn, Kessel.canId).second.get<std::uint16_t>() & 0x0001U) != 0U);

    const std::vector<std::uint8_t> observedShortId{0xc2, 0x01, 0x0a, 0x1b, 0x0b, 0x00, 0x00};
    const auto [shortProperty, shortValue] = processCanMessage(observedShortId, 0x180);
    assert(shortProperty.name == "UNKNOWN_000A");
    assert(shortValue.get<float>() == 6923.0f);

    const std::vector<std::uint8_t> observedExtendedId{0xd2, 0x22, 0xfa, 0x09, 0x17, 0xfc, 0x18};
    const auto [extendedProperty, extendedValue] = processCanMessage(observedExtendedId, 0x480);
    assert(extendedProperty.name == "EXV_REGELABWEICHUNG");
    assert(extendedValue.get<float>() == -100.0f);

    const std::vector<std::uint8_t> operatingStatusResponse{0xd2, 0x22, 0xfa, 0x4e, 0x6a, 0x00, 0x20};
    assert(processCanMessage(operatingStatusResponse, 0x480).second.get<float>() == 32.0f);

    processNextTransmission();
    assert(test_canbus.sent_data.empty());
    queueTransmission(WPM, Property::kPROGRAMMSCHALTER, 0x1234);
    queueTransmission(Kessel, Property::kMINUTE, 0x5678);
    assert(test_canbus.sent_data.empty());
    assert(conditionalRequests.empty());

    processNextTransmission();
    assert(test_canbus.sent_data.size() == 1);
    assert(test_canbus.sent_data[0] == (std::vector<std::uint8_t>{
        static_cast<std::uint8_t>(WPM.getWriteId() >> 8U), static_cast<std::uint8_t>(WPM.getWriteId()),
        0xfa, static_cast<std::uint8_t>(Property::kPROGRAMMSCHALTER.id >> 8U),
        static_cast<std::uint8_t>(Property::kPROGRAMMSCHALTER.id), 0x12, 0x34}));
    assert(conditionalRequests.size() == 1);
    assert(conditionalRequests.front()._request.first.canId == WPM.canId);
    assert(conditionalRequests.front()._request.second.id == Property::kPROGRAMMSCHALTER.id);
    assert(!conditionalRequests.front()._condition());

    processNextTransmission();
    assert(test_canbus.sent_data.size() == 2);
    assert(test_canbus.sent_data[1] == (std::vector<std::uint8_t>{
        static_cast<std::uint8_t>(Kessel.getWriteId() >> 8U), static_cast<std::uint8_t>(Kessel.getWriteId()),
        0xfa, static_cast<std::uint8_t>(Property::kMINUTE.id >> 8U),
        static_cast<std::uint8_t>(Property::kMINUTE.id), 0x56, 0x78}));
    assert(conditionalRequests.size() == 2);
    assert(conditionalRequests.back()._request.second.id == Property::kMINUTE.id);
    assert(transmissions.empty());
    processNextTransmission();
    assert(test_canbus.sent_data.size() == 2);

    sendData(Kessel, Property::kAUSLEGUNGSTEMPERATUR,
             *GetRawByType(SimpleVariant(-7.2f), Property::kAUSLEGUNGSTEMPERATUR.type));
    assert(test_canbus.sent_data.back() == (std::vector<std::uint8_t>{0x30, 0x00, 0xfa, 0x06, 0x65, 0xff, 0xb8}));
    sendData(Kessel, Property::kWAERMEBEDARF,
             *GetRawByType(SimpleVariant(6.4f), Property::kWAERMEBEDARF.type));
    assert(test_canbus.sent_data.back() == (std::vector<std::uint8_t>{0x30, 0x00, 0xfa, 0x06, 0x66, 0x00, 0x40}));

    requestData(Manager, Property::kSTATUS_4E5E);
    assert(test_canbus.sent_data.back() == (std::vector<std::uint8_t>{
        static_cast<std::uint8_t>(Manager.getReadId() >> 8U), static_cast<std::uint8_t>(Manager.getReadId()),
        0xfa, 0x4e, 0x5e, 0x00, 0x00}));
    requestData(Manager, Property::kSTATUS_4E6A);
    assert(test_canbus.sent_data.back() == (std::vector<std::uint8_t>{
        static_cast<std::uint8_t>(Manager.getReadId() >> 8U), static_cast<std::uint8_t>(Manager.getReadId()),
        0xfa, 0x4e, 0x6a, 0x00, 0x00}));

    requestData(Kessel, Property::kSTATUS_01D2);
    assert(test_canbus.sent_data.back() == (std::vector<std::uint8_t>{
        static_cast<std::uint8_t>(Kessel.getReadId() >> 8U), static_cast<std::uint8_t>(Kessel.getReadId()),
        0xfa, 0x01, 0xd2, 0x00, 0x00}));

    requestData(IWS, Property::kVERDICHTER_STARTS_K);
    assert(test_canbus.sent_data.back() == (std::vector<std::uint8_t>{
        static_cast<std::uint8_t>(IWS.getReadId() >> 8U), static_cast<std::uint8_t>(IWS.getReadId()),
        0xfa, 0x07, 0x1c, 0x00, 0x00}));
    requestData(IWS, Property::kVERDICHTER_STARTS);
    assert(test_canbus.sent_data.back() == (std::vector<std::uint8_t>{
        static_cast<std::uint8_t>(IWS.getReadId() >> 8U), static_cast<std::uint8_t>(IWS.getReadId()),
        0xfa, 0x07, 0x1d, 0x00, 0x00}));

    const std::vector<std::uint8_t> startsThousands{0xd2, 0x22, 0xfa, 0x07, 0x1c, 0x00, 0x0a};
    const std::vector<std::uint8_t> startsRemainder{0xd2, 0x22, 0xfa, 0x07, 0x1d, 0x01, 0x56};
    const auto [thousandsProperty, thousandsValue] = processCanMessage(startsThousands, IWS.canId);
    const auto [remainderProperty, remainderValue] = processCanMessage(startsRemainder, IWS.canId);
    assert(thousandsProperty.id == Property::kVERDICHTER_STARTS_K.id);
    assert(remainderProperty.id == Property::kVERDICHTER_STARTS.id);
    assert(thousandsValue.get<std::uint16_t>() * 1000 + remainderValue.get<std::uint16_t>() == 10342);
}
