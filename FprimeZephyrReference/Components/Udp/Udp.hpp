// ======================================================================
// \title  Udp.hpp
// \author root
// \brief  hpp file for Udp component implementation class
// ======================================================================

#ifndef FprimeZephyrReference_Udp_HPP
#define FprimeZephyrReference_Udp_HPP

#include "FprimeZephyrReference/Components/Udp/UdpComponentAc.hpp"
#include <zephyr/kernel.h>
#include <zephyr/net/net_if.h>
#include <zephyr/net/net_mgmt.h>
#include <zephyr/net/wifi_mgmt.h>
#include <zephyr/net/socket.h>
#include <cstring>
#include <zephyr/drivers/sensor.h>

namespace FprimeZephyrReference {

class Udp final : public UdpComponentBase {
  public:
    // ----------------------------------------------------------------------
    // Component construction and destruction
    // ----------------------------------------------------------------------

    //! Construct Udp object
    Udp(const char* const compName  //!< The component name
    );

    //! Destroy Udp object
    ~Udp();
    
    const struct device* m_tempDev = DEVICE_DT_GET(DT_ALIAS(die_temp0));
    bool connectWifi(const char* ssid, const char* psk);
    bool configure(const char* ssid, const char* psk, const char* ip, U16 port); 
    void send_data(U32 data);

  private:

    void run_handler(FwIndexType portNum,  //!< The port number
                      U32 context           //!< The call order
                      ) override;
    // ----------------------------------------------------------------------
    // Handler implementations for typed input ports
    // ---------------------------------------------------------------------
    void sendData_handler(FwIndexType portNum,  //!< The port number
                          Fw::Buffer& fwBuffer  //!< The buffer
                          ) override;

    Drv::ByteStreamStatus packAndSend(const U8* data, FwSizeType size, U8 msgType);
    static constexpr FwSizeType HEADER_SIZE = 7;   // type(1) + seq(2) + length(4)
    static constexpr FwSizeType MAX_PACKET  = 1400;
    U8  m_txMem[MAX_PACKET];
    U16 m_seq = 0;
    bool sendBytes(const U8* data, FwSizeType size, U8 msgType);


  private:
  void sendImage_handler(FwIndexType portNum, Fw::Buffer& fwBuffer) override;
  U16 m_imageId = 0;
    // ----------------------------------------------------------------------
    // Handler implementations for commands
    // ----------------------------------------------------------------------
    int m_sock = -1;
    struct sockaddr_in m_dst;
    //! Handler implementation for command testUdp
    void testUdp_cmdHandler(FwOpcodeType opCode,  //!< The opcode
                            U32 cmdSeq,           //!< The command sequence number
                            U32 any_num) override;
};

}  // namespace FprimeZephyrReference

#endif
