// ======================================================================
// \title  CameraManager.cpp
// \author root
// \brief  cpp file for CameraManager component implementation class
// ======================================================================

#include "FprimeZephyrReference/Components/CameraManager/CameraManager.hpp"
#include "Fw/Logger/Logger.hpp"

#include <errno.h>
#include <zephyr/drivers/spi.h>

#define PHOTO_WIDTH 96
#define PHOTO_HEIGHT 96
#define PHOTO_MAGIC "PICJPG01"

static const struct device *const camera = DEVICE_DT_GET(DT_NODELABEL(arducam));

namespace FprimeZephyrReference {

// ----------------------------------------------------------------------
// Component construction and destruction
// ----------------------------------------------------------------------

CameraManager ::CameraManager(const char* const compName) : CameraManagerComponentBase(compName) {}

CameraManager ::~CameraManager() {}

// ----------------------------------------------------------------------
// Handler implementations for commands
// ----------------------------------------------------------------------

int CameraManager ::release_buffer(struct video_buffer *buffer)
{
	int ret = video_buffer_release(buffer);

	if (ret < 0) {
		printk("Could not release camera buffer: %d\n", ret);
	}

	return ret;
}

void CameraManager ::TakePicture_cmdHandler(FwOpcodeType opCode, U32 cmdSeq) {
    // TODO

    if (!device_is_ready(camera)) {
		//printk("Camera video device is not ready\n");
        this->log_ACTIVITY_HI_has_taken(Fw::On::OFF);
        this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::OK);
		return;
	}
    struct video_format format = {
		.type = VIDEO_BUF_TYPE_OUTPUT,
		.pixelformat = VIDEO_PIX_FMT_JPEG,
		.width = PHOTO_WIDTH,
		.height = PHOTO_HEIGHT,
	};
	struct video_buffer *buffer;
	struct video_buffer *captured_buffer;
	uint8_t length_bytes[sizeof(uint32_t)];
	uint32_t image_size;
	int ret;
	this->log_ACTIVITY_HI_has_taken(Fw::On::ON);

    // if (!device_is_ready(camera)) {
	// 	//printk("Camera video device is not ready\n");
    //     Fw::Logger::log("Camera video device is not ready\n");
    //     this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::OK);
	// 	return;
	// }
	// // if (!device_is_ready(serial)) {
	// // 	Fw::Logger::log("USB serial console is not ready\n");
	// // 	return;
	// // }

	// ret = video_set_format(camera, &format);
    // video_get_format(camera, &format);
	// if (ret < 0) {
	// 	Fw::Logger::log("Could not set JPEG format");
    //     this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::OK);
	// 	return;
	// }

    // buffer = video_buffer_alloc(format.size, K_NO_WAIT);
	// if (buffer == NULL) {
	// 	Fw::Logger::log("Could not allocate byte camera buffer\n");
    //     this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::OK);
	// 	return;
	// }
	// buffer->type = VIDEO_BUF_TYPE_OUTPUT;

	// Fw::Logger::log("Camera ready. Run the laptop receiver to capture a JPEG.\n");

    // ret = video_enqueue(camera, buffer);
	// if (ret < 0) {
	// 	Fw::Logger::log("Could not queue camera buffer");
	// 	release_buffer(buffer);
    //     this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::OK);
	// 	return;
	// }

	// ret = video_stream_start(camera, VIDEO_BUF_TYPE_OUTPUT);
	// if (ret < 0) {
	// 	Fw::Logger::log("Could not start camera");
    //     this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::OK);
	// 	return;
	// }

    // ret = video_dequeue(camera, &captured_buffer, K_SECONDS(30));
	// if (ret < 0) {
	// 	int stop_ret = video_stream_stop(camera, VIDEO_BUF_TYPE_OUTPUT);

	// 	if (stop_ret < 0) {
	// 		Fw::Logger::log("Could not stop camera after capture failure");
	// 	}
	// 	Fw::Logger::log("Camera capture failed:");
    //     this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::OK);
	// 	return;
	// }
	// if (captured_buffer == NULL) {
	// 	ret = video_stream_stop(camera, VIDEO_BUF_TYPE_OUTPUT);
	// 	if (ret < 0) {
	// 		Fw::Logger::log("Could not stop camera after empty capture");
	// 	}
	// 	Fw::Logger::log("Camera returned an empty buffer\n");
    //     this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::OK);
	// 	return;
	// }
	// buffer = captured_buffer;

	// ret = video_stream_stop(camera, VIDEO_BUF_TYPE_OUTPUT);
	// if (ret < 0) {
	// 	Fw::Logger::log("Could not stop camera");
	// 	release_buffer(buffer);
    //     this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::OK);
	// 	return;
	// }
    // release_buffer(buffer);
    this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::OK);
}

}  // namespace FprimeZephyrReference
