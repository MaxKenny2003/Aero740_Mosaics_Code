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
    

    bool connectWifi(const char* ssid, const char* psk);
    bool configure(const char* ssid, const char* psk, const char* ip, U16 port); 
    void send_data(U32 data);

  private:
    // ----------------------------------------------------------------------
    // Handler implementations for typed input ports
    // ----------------------------------------------------------------------
    //! Handler implementation for data
    void data_handler(FwIndexType portNum,  //!< The port number
                      U32 num) override;

  private:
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
