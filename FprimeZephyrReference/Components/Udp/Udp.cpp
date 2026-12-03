// ======================================================================
// \title  Udp.cpp
// \author root
// \brief  cpp file for Udp component implementation class
// ======================================================================

#include "FprimeZephyrReference/Components/Udp/Udp.hpp"
#include "Fw/Logger/Logger.hpp"
namespace FprimeZephyrReference {

namespace {
K_SEM_DEFINE(wifi_sem, 0, 1);
struct net_mgmt_event_callback wifi_cb;
int wifi_status = -1;

void wifi_event_handler(struct net_mgmt_event_callback* cb, uint64_t event, struct net_if*) {
    if (event == NET_EVENT_WIFI_CONNECT_RESULT) {
        wifi_status = ((const struct wifi_status*)cb->info)->status;
        k_sem_give(&wifi_sem);
    }
}
}

// ----------------------------------------------------------------------
// Component construction and destruction
// ----------------------------------------------------------------------

Udp ::Udp(const char* const compName) : UdpComponentBase(compName) {}

Udp ::~Udp() {}

// ----------------------------------------------------------------------
// Handler implementations for typed input ports
// ----------------------------------------------------------------------

// Called by configure
bool Udp::connectWifi(const char* ssid, const char* psk) {
    net_mgmt_init_event_callback(&wifi_cb, wifi_event_handler, NET_EVENT_WIFI_CONNECT_RESULT);
    net_mgmt_add_event_callback(&wifi_cb);

    struct wifi_connect_req_params p = {};
    p.ssid = (const uint8_t*)ssid;
    p.ssid_length = strlen(ssid);
    p.psk = (const uint8_t*)psk;
    p.psk_length = strlen(psk);
    p.security = WIFI_SECURITY_TYPE_PSK;
    p.band = WIFI_FREQ_BAND_2_4_GHZ;
    p.channel = WIFI_CHANNEL_ANY;

    if (net_mgmt(NET_REQUEST_WIFI_CONNECT, net_if_get_default(), &p, sizeof(p)) != 0) {
        return false;
    }
    if (k_sem_take(&wifi_sem, K_SECONDS(15)) != 0) {
        return false;
    }
    return wifi_status == 0;
}

bool Udp::configure(const char* ssid, const char* psk, const char* ip, U16 port) {
    if (!connectWifi(ssid, psk)) {
        Fw::Logger::log("[Udp] connectWifi failed, wifi_status=%d\n", wifi_status);
        return false;
    }

    m_sock = zsock_socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (m_sock < 0) {
        Fw::Logger::log("[Udp] zsock_socket failed, errno=%d\n", errno);
        return false;
    }

    m_dst = {};
    m_dst.sin_family = AF_INET;
    m_dst.sin_port = htons(port);
    zsock_inet_pton(AF_INET, ip, &m_dst.sin_addr);
    Fw::Logger::log("[Udp] Configured OK, m_sock=%d\n", m_sock);
    return true;
}

void Udp ::send_data(U32 data)
{
    if (m_sock < 0) {
        Fw::Logger::log("[Udp] send_data aborted: m_sock=%d\n", m_sock);
        return;
    }
    int r = zsock_sendto(m_sock, &data, sizeof(data), 0, (struct sockaddr*)&m_dst, sizeof(m_dst));
    if (r < 0) {
        Fw::Logger::log("[Udp] zsock_sendto failed, errno=%d\n", errno);
    } else {
        this->log_ACTIVITY_HI_sent_out_message(data);
    }
}

Drv::ByteStreamStatus Udp::packAndSend(const U8* data, FwSizeType size, U8 msgType) {
    if (HEADER_SIZE + size > MAX_PACKET) {
        return Drv::ByteStreamStatus::OTHER_ERROR;   // too big: chunk it instead
    }

    const U16 seq = this->m_seq++;
    const U32 len = static_cast<U32>(size);

    U8* p = this->m_txMem;
    p[0] = msgType;
    p[1] = static_cast<U8>(seq >> 8);
    p[2] = static_cast<U8>(seq & 0xFF);
    p[3] = static_cast<U8>(len >> 24);
    p[4] = static_cast<U8>(len >> 16);
    p[5] = static_cast<U8>(len >> 8);
    p[6] = static_cast<U8>(len & 0xFF);
    memcpy(p + HEADER_SIZE, data, size);

    Fw::Buffer buf(this->m_txMem, HEADER_SIZE + size);
    return this->toDriver_out(0, buf);
}

void Udp::sendData_handler(FwIndexType portNum, Fw::Buffer& fwBuffer) {
    // Pass msgType however you like; hardcoded here for simplicity
    this->sendBytes(fwBuffer.getData(), fwBuffer.getSize(), 0);
}

bool Udp::sendBytes(const U8* data, FwSizeType size, U8 msgType) {
    if (m_sock < 0) {
        Fw::Logger::log("[Udp] send aborted: m_sock=%d\n", m_sock);
        return false;
    }
    if (HEADER_SIZE + size > MAX_PACKET) {
        Fw::Logger::log("[Udp] payload too large: %u\n", static_cast<unsigned>(size));
        return false;   // or chunk it
    }

    const U16 seq = m_seq++;
    const U32 len = static_cast<U32>(size);
    U8* p = m_txMem;
    p[0] = msgType;
    p[1] = static_cast<U8>(seq >> 8);
    p[2] = static_cast<U8>(seq & 0xFF);
    p[3] = static_cast<U8>(len >> 24);
    p[4] = static_cast<U8>(len >> 16);
    p[5] = static_cast<U8>(len >> 8);
    p[6] = static_cast<U8>(len & 0xFF);
    memcpy(p + HEADER_SIZE, data, size);

    int r = zsock_sendto(m_sock, m_txMem, HEADER_SIZE + size, 0,
                         (struct sockaddr*)&m_dst, sizeof(m_dst));
    if (r < 0) {
        Fw::Logger::log("[Udp] zsock_sendto failed, errno=%d\n", errno);
        return false;
    }
    this->log_ACTIVITY_HI_sent_out_message(static_cast<U32>(size));
    return true;
}
// ----------------------------------------------------------------------
// Handler implementations for commands
// ----------------------------------------------------------------------

void Udp ::testUdp_cmdHandler(FwOpcodeType opCode, U32 cmdSeq, U32 any_num) {
    U8 raw[4] = {
        static_cast<U8>(any_num >> 24),
        static_cast<U8>(any_num >> 16),
        static_cast<U8>(any_num >> 8),
        static_cast<U8>(any_num & 0xFF)
    };

    bool ok = this->sendBytes(raw, sizeof(raw), 0);

    this->cmdResponse_out(opCode, cmdSeq,
        ok ? Fw::CmdResponse::OK : Fw::CmdResponse::EXECUTION_ERROR);
}

void Udp ::run_handler(FwIndexType portNum, U32 context) {
    if (!device_is_ready(m_tempDev)) {
        return;
    }
    struct sensor_value v;
    if (sensor_sample_fetch(m_tempDev) == 0 &&
        sensor_channel_get(m_tempDev, SENSOR_CHAN_DIE_TEMP, &v) == 0) {

        const F32 temp = static_cast<F32>(sensor_value_to_double(&v));
        this->tlmWrite_DieTemp(temp);

        // Pack the F32's bits as big-endian bytes
        U32 bits;
        memcpy(&bits, &temp, sizeof(bits));
        U8 raw[4] = {
            static_cast<U8>(bits >> 24),
            static_cast<U8>(bits >> 16),
            static_cast<U8>(bits >> 8),
            static_cast<U8>(bits & 0xFF)
        };
        this->sendBytes(raw, sizeof(raw), 2);   // type 2 = die temp
    }
}

}  // namespace FprimeZephyrReference
