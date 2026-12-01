// ======================================================================
// \title  CameraManager.hpp
// \author root
// \brief  hpp file for CameraManager component implementation class
// ======================================================================

#ifndef FprimeZephyrReference_CameraManager_HPP
#define FprimeZephyrReference_CameraManager_HPP

#include "FprimeZephyrReference/Components/CameraManager/CameraManagerComponentAc.hpp"
#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <zephyr/drivers/uart.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>
#include <zephyr/sys/byteorder.h>
#include <zephyr/video/video.h>

namespace FprimeZephyrReference {

class CameraManager final : public CameraManagerComponentBase {
  public:
    // ----------------------------------------------------------------------
    // Component construction and destruction
    // ----------------------------------------------------------------------

    //! Construct CameraManager object
    CameraManager(const char* const compName  //!< The component name
    );

    //! Destroy CameraManager object
    ~CameraManager();

    int release_buffer(struct video_buffer *buffer);
  private:
    // ----------------------------------------------------------------------
    // Handler implementations for commands
    // ----------------------------------------------------------------------

    //! Handler implementation for command TakePicture
    void TakePicture_cmdHandler(FwOpcodeType opCode,  //!< The opcode
                                U32 cmdSeq            //!< The command sequence number
                                ) override;
};

}  // namespace FprimeZephyrReference

#endif
