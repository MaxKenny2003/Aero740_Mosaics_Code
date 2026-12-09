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
K_SEM_DEFINE(ipv4_sem, 0, 1);
struct net_mgmt_event_callback wifi_cb;
struct net_mgmt_event_callback ipv4_cb;
int wifi_status = -1;

void wifi_event_handler(struct net_mgmt_event_callback* cb, uint64_t event, struct net_if*) {
    if (event == NET_EVENT_WIFI_CONNECT_RESULT) {
        wifi_status = ((const struct wifi_status*)cb->info)->status;
        k_sem_give(&wifi_sem);
    } else if (event == NET_EVENT_IPV4_ADDR_ADD) {
        k_sem_give(&ipv4_sem);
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
    struct net_if* iface = net_if_get_default();
    if (iface == nullptr) {
        Fw::Logger::log("[Udp] No default network interface\n");
        return false;
    }

    net_mgmt_init_event_callback(&wifi_cb, wifi_event_handler, NET_EVENT_WIFI_CONNECT_RESULT);
    net_mgmt_add_event_callback(&wifi_cb);

    net_mgmt_init_event_callback(&ipv4_cb, wifi_event_handler, NET_EVENT_IPV4_ADDR_ADD);
    net_mgmt_add_event_callback(&ipv4_cb);

    struct wifi_connect_req_params p = {};
    p.ssid = (const uint8_t*)ssid;
    p.ssid_length = strlen(ssid);
    p.psk = (const uint8_t*)psk;
    p.psk_length = strlen(psk);
    p.security = WIFI_SECURITY_TYPE_PSK;
    p.band = WIFI_FREQ_BAND_2_4_GHZ;
    p.channel = WIFI_CHANNEL_ANY;

    if (net_mgmt(NET_REQUEST_WIFI_CONNECT, iface, &p, sizeof(p)) != 0) {
        Fw::Logger::log("[Udp] NET_REQUEST_WIFI_CONNECT failed\n");
        return false;
    }
    if (k_sem_take(&wifi_sem, K_SECONDS(15)) != 0 || wifi_status != 0) {
        Fw::Logger::log("[Udp] Wi-Fi connect failed, status=%d\n", wifi_status);
        return false;
    }

    // Check if an IPv4 address is already assigned (e.g., static IP), otherwise wait for DHCP
    if (net_if_ipv4_get_global_addr(iface, NET_ADDR_PREFERRED) == nullptr) {
        if (k_sem_take(&ipv4_sem, K_SECONDS(15)) != 0) {
            Fw::Logger::log("[Udp] Timed out waiting for IPv4 address\n");
            return false;
        }
    }

    // Log the assigned IPv4 address for easy verification
    char addr_str[NET_IPV4_ADDR_LEN];
    struct in_addr* addr = net_if_ipv4_get_global_addr(iface, NET_ADDR_PREFERRED);
    if (addr != nullptr) {
        net_addr_ntop(AF_INET, addr, addr_str, sizeof(addr_str));
        Fw::Logger::log("[Udp] Assigned IPv4: %s\n", addr_str);
    }

    return true;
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

void Udp::sendImage_handler(FwIndexType portNum, Fw::Buffer& fwBuffer) {
    const U8* data = fwBuffer.getData();
    const FwSizeType size = fwBuffer.getSize();

    if (m_sock < 0 || data == nullptr || size == 0) {
        Fw::Logger::log("[Udp] image send aborted\n");
        return;
    }

    // Image packet payload: [imageId U16][chunkIdx U16][chunkCnt U16][jpeg bytes]
    constexpr FwSizeType IMG_HDR = 6;
    constexpr FwSizeType IMG_CHUNK_MAX = 256;   // stays under the MTU
    FwSizeType chunk = MAX_PACKET - HEADER_SIZE - IMG_HDR;
    if (chunk > IMG_CHUNK_MAX) chunk = IMG_CHUNK_MAX;

    const U16 imageId = m_imageId++;
    const U16 chunkCnt = static_cast<U16>((size + chunk - 1) / chunk);

    for (U16 idx = 0; idx < chunkCnt; idx++) {
        const FwSizeType off = static_cast<FwSizeType>(idx) * chunk;
        const FwSizeType n = (size - off < chunk) ? (size - off) : chunk;
        const U16 seq = m_seq++;
        const U32 len = static_cast<U32>(IMG_HDR + n);

        U8* p = m_txMem;
        p[0] = 1;                                   // msgType 1 = image chunk
        p[1] = static_cast<U8>(seq >> 8);
        p[2] = static_cast<U8>(seq & 0xFF);
        p[3] = static_cast<U8>(len >> 24);
        p[4] = static_cast<U8>(len >> 16);
        p[5] = static_cast<U8>(len >> 8);
        p[6] = static_cast<U8>(len & 0xFF);
        p[7]  = static_cast<U8>(imageId >> 8);
        p[8]  = static_cast<U8>(imageId & 0xFF);
        p[9]  = static_cast<U8>(idx >> 8);
        p[10] = static_cast<U8>(idx & 0xFF);
        p[11] = static_cast<U8>(chunkCnt >> 8);
        p[12] = static_cast<U8>(chunkCnt & 0xFF);
        memcpy(p + HEADER_SIZE + IMG_HDR, data + off, n);

        int r = -1;
        for (int attempt = 0; attempt < 5; attempt++) {
            r = zsock_sendto(m_sock, m_txMem, HEADER_SIZE + IMG_HDR + n, 0,
                             (struct sockaddr*)&m_dst, sizeof(m_dst));
            if (r >= 0) break;
            if (errno == ENOMEM || errno == ENOBUFS || errno == EAGAIN) {
                k_msleep(10);                       // net buffers exhausted, back off
            } else {
                break;
            }
        }
        if (r < 0) {
            Fw::Logger::log("[Udp] image chunk %u failed, errno=%d\n", idx, errno);
            this->log_WARNING_HI_ImageSendFailed(imageId, idx);
            return;
        }
        k_msleep(2);                                // pace the burst
    }

    this->log_ACTIVITY_HI_ImageSent(imageId, static_cast<U32>(size), chunkCnt);
}

}  // namespace FprimeZephyrReference
