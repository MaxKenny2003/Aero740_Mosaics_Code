// ======================================================================
// \title  CameraManager.hpp
// \author root
// \brief  hpp file for CameraManager component implementation class
// ======================================================================

#ifndef FprimeZephyrReference_CameraManager_HPP
#define FprimeZephyrReference_CameraManager_HPP

#include "FprimeZephyrReference/Components/CameraManager/CameraManagerComponentAc.hpp"

#include <errno.h>
#include <zephyr/drivers/video.h>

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
    int release_buffer(::video_buffer *buffer);
    bool configure();
  private:
    // ----------------------------------------------------------------------
    // Handler implementations for commands
    // ----------------------------------------------------------------------
    struct video_format m_format{};
    bool m_configured = false;
    //! Handler implementation for command TakePicture
    //!
    //! Take a picture and send it over the image port
    void TakePicture_cmdHandler(FwOpcodeType opCode,  //!< The opcode
                                U32 cmdSeq            //!< The command sequence number
                                ) override;
};

}  // namespace FprimeZephyrReference

#endif
