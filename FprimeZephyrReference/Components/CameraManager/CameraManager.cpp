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

bool CameraManager::configure() {
    if (!device_is_ready(camera)) {
        printk("Camera video device is not ready\n");
        return false;
    }
    this->m_format = {
        .type = VIDEO_BUF_TYPE_OUTPUT,
        .pixelformat = VIDEO_PIX_FMT_JPEG,
        .width = PHOTO_WIDTH,
        .height = PHOTO_HEIGHT,
    };
    int ret = video_set_format(camera, &this->m_format);
    if (ret < 0) {
        printk("Could not set JPEG format: %d\n", ret);
        return false;
    }
    this->m_configured = true;
    return true;
}

void CameraManager ::TakePicture_cmdHandler(FwOpcodeType opCode, U32 cmdSeq) {
    Fw::CmdResponse result = Fw::CmdResponse::EXECUTION_ERROR;

    if (!this->m_configured || !device_is_ready(camera)) {
        this->log_WARNING_HI_CaptureFailed(Fw::LogStringArg("camera not ready/configured"));
        this->log_ACTIVITY_HI_has_taken(Fw::On::OFF);
        this->cmdResponse_out(opCode, cmdSeq, result);
        return;
    }

    struct video_buffer *captured_buffer = nullptr;
    int ret = 0;

    // Capture up to 2 frames: if attempt 0 returns stale FIFO tail bytes
    // left over from a previous stream_stop (no 0xFF 0xD8 header), discard it
    // and immediately dequeue the fresh frame.
    for (int attempt = 0; attempt < 2; attempt++) {
        struct video_buffer *buffer = video_buffer_alloc(this->m_format.size, K_NO_WAIT);
        if (buffer == NULL) {
            printk("Could not allocate %u-byte camera buffer\n", this->m_format.size);
            this->log_WARNING_HI_CaptureFailed(Fw::LogStringArg("buffer alloc failed"));
            break;
        }
        buffer->type = VIDEO_BUF_TYPE_OUTPUT;

        ret = video_enqueue(camera, buffer);
        if (ret < 0) {
            printk("Could not queue camera buffer: %d\n", ret);
            release_buffer(buffer);
            this->log_WARNING_HI_CaptureFailed(Fw::LogStringArg("video_enqueue failed"));
            break;
        }

        if (attempt == 0) {
            ret = video_stream_start(camera, VIDEO_BUF_TYPE_OUTPUT);
            if (ret < 0) {
                printk("Could not start camera: %d\n", ret);
                this->log_WARNING_HI_CaptureFailed(Fw::LogStringArg("stream_start failed"));
                break;
            }
        }

        struct video_buffer *tmp_buf = nullptr;
        ret = video_dequeue(camera, &tmp_buf, K_SECONDS(30));
        if (ret < 0 || tmp_buf == NULL) {
            printk("Camera capture failed on attempt %d: %d\n", attempt, ret);
            this->log_WARNING_HI_CaptureFailed(Fw::LogStringArg("video_dequeue failed"));
            break;
        }

        // Valid JPEG always starts with SOI marker 0xFF 0xD8
        if (tmp_buf->bytesused >= 4 &&
            tmp_buf->buffer[0] == 0xFF &&
            tmp_buf->buffer[1] == 0xD8) {
            captured_buffer = tmp_buf;
            break;
        }

        printk("Discarding stale/malformed frame on attempt %d (first2=%02x%02x)\n",
               attempt, tmp_buf->buffer[0], tmp_buf->buffer[1]);
        release_buffer(tmp_buf);
    }

    // Always stop the stream before transmitting over UDP
    int stop_ret = video_stream_stop(camera, VIDEO_BUF_TYPE_OUTPUT);
    if (stop_ret < 0) {
        printk("Could not stop camera: %d\n", stop_ret);
    }

    if (captured_buffer != nullptr) {
        Fw::Buffer fwBuf(captured_buffer->buffer, captured_buffer->bytesused);
        this->imageOut_out(0, fwBuf);
        this->log_ACTIVITY_HI_ImageSent(captured_buffer->bytesused);
        this->log_ACTIVITY_HI_has_taken(Fw::On::ON);
        release_buffer(captured_buffer);
        result = Fw::CmdResponse::OK;
    } else {
        this->log_ACTIVITY_HI_has_taken(Fw::On::OFF);
    }

    this->cmdResponse_out(opCode, cmdSeq, result);
}

}  // namespace FprimeZephyrReference