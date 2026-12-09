#include "FprimeZephyrReference/Components/CameraManager/CameraManager.hpp"
#include "Fw/Logger/Logger.hpp"
#include "Fw/Buffer/Buffer.hpp"

#include <Fw/Log/LogString.hpp>


#define PHOTO_WIDTH 96
#define PHOTO_HEIGHT 96
#define PHOTO_MAGIC "PICJPG01"

static const struct device *const camera = DEVICE_DT_GET(DT_NODELABEL(arducam));



static int release_buffer(struct video_buffer *buffer)
{
	int ret = video_buffer_release(buffer);

	if (ret < 0) {
		printk("Could not release camera buffer: %d\n", ret);
	}

	return ret;
}

namespace FprimeZephyrReference {

CameraManager ::CameraManager(const char* const compName) : CameraManagerComponentBase(compName) {}

CameraManager ::~CameraManager() {}

#define JPEG_BUF_SIZE 19000   // must be >= format.size

int CameraManager ::release_buffer(::video_buffer *buffer)
{
    int ret = video_buffer_release(buffer);
    if (ret < 0) {
        Fw::Logger::log("Could not release camera buffer: %d\n", ret);
    }
    return ret;
}

void CameraManager ::TakePicture_cmdHandler(FwOpcodeType opCode, U32 cmdSeq) {
    Fw::CmdResponse result = Fw::CmdResponse::EXECUTION_ERROR;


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

	if (!device_is_ready(camera)) {
		printk("Camera video device is not ready\n");
		return;
	}

    ret = video_set_format(camera, &format);
	if (ret < 0) {
		printk("Could not set JPEG format: %d\n", ret);
		return;
	}

    if (!device_is_ready(camera)) {
        this->log_WARNING_HI_CaptureFailed(Fw::LogStringArg("device not ready"));
        this->log_ACTIVITY_HI_has_taken(Fw::On::OFF);
        this->cmdResponse_out(opCode, cmdSeq, result);
        return;
    }

    buffer = video_buffer_alloc(format.size, K_NO_WAIT);
	if (buffer == NULL) {
		printk("Could not allocate %u-byte camera buffer\n", format.size);
		return;
	}

    buffer->type = VIDEO_BUF_TYPE_OUTPUT;

    printk("Camera ready. Run the laptop receiver to capture a %ux%u JPEG.\n",
	       format.width, format.height);

    ret = video_enqueue(camera, buffer);
	if (ret < 0) {
		printk("Could not queue camera buffer: %d\n", ret);
		release_buffer(buffer);
		return;
	}

    ret = video_stream_start(camera, VIDEO_BUF_TYPE_OUTPUT);
	if (ret < 0) {
		printk("Could not start camera: %d\n", ret);
		return;
	}

    ret = video_dequeue(camera, &captured_buffer, K_SECONDS(30));
	if (ret < 0) {
		int stop_ret = video_stream_stop(camera, VIDEO_BUF_TYPE_OUTPUT);

		if (stop_ret < 0) {
			printk("Could not stop camera after capture failure: %d\n", stop_ret);
		}
		printk("Camera capture failed: %d\n", ret);
		return;
	}
	if (captured_buffer == NULL) {
		ret = video_stream_stop(camera, VIDEO_BUF_TYPE_OUTPUT);
		if (ret < 0) {
			printk("Could not stop camera after empty capture: %d\n", ret);
		}
		printk("Camera returned an empty buffer\n");
		return;
	}
	buffer = captured_buffer;

    ret = video_stream_stop(camera, VIDEO_BUF_TYPE_OUTPUT);
	if (ret < 0) {
		printk("Could not stop camera: %d\n", ret);
		release_buffer(buffer);
		return;
	}

    Fw::Buffer fwBuf(captured_buffer->buffer, captured_buffer->bytesused);
        this->imageOut_out(0, fwBuf);
        this->log_ACTIVITY_HI_ImageSent(captured_buffer->bytesused);
        result = Fw::CmdResponse::OK;

    release_buffer(captured_buffer);
    // No release_buffer: the buffer is static
    this->cmdResponse_out(opCode, cmdSeq, result);
}

}  // namespace FprimeZephyrReference