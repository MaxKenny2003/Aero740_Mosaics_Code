#include "FprimeZephyrReference/Components/CameraManager/CameraManager.hpp"
#include "Fw/Logger/Logger.hpp"
#include "Fw/Buffer/Buffer.hpp"

#include <Fw/Log/LogString.hpp>


#define PHOTO_WIDTH 96
#define PHOTO_HEIGHT 96

#define CP(n) do { \
    size_t _u = 0; k_thread_stack_space_get(k_current_get(), &_u); \
    Fw::Logger::log("[Cam] cp%d unused=%u\n", n, (unsigned)_u); \
} while (0)

static const struct device *const camera = DEVICE_DT_GET(DT_NODELABEL(arducam));

namespace FprimeZephyrReference {

CameraManager ::CameraManager(const char* const compName) : CameraManagerComponentBase(compName) {}

CameraManager ::~CameraManager() {}

#define JPEG_BUF_SIZE 19000   // must be >= format.size
static uint8_t jpeg_mem[JPEG_BUF_SIZE] __aligned(4);
static struct video_buffer jpeg_vbuf;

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

    if (!device_is_ready(camera)) {
        this->log_WARNING_HI_CaptureFailed(Fw::LogStringArg("device not ready"));
        this->log_ACTIVITY_HI_has_taken(Fw::On::OFF);
        this->cmdResponse_out(opCode, cmdSeq, result);
        return;
    }

    struct video_format format = {
        .type = VIDEO_BUF_TYPE_OUTPUT,
        .pixelformat = VIDEO_PIX_FMT_JPEG,
        .width = PHOTO_WIDTH,
        .height = PHOTO_HEIGHT,
    };
    struct video_buffer *captured = NULL;
    int ret;

    CP(1);
    ret = video_set_format(camera, &format);
    if (ret < 0) {
        this->log_WARNING_HI_CaptureFailed(Fw::LogStringArg("set_format"));
        this->cmdResponse_out(opCode, cmdSeq, result);
        return;
    }
    video_get_format(camera, &format);
    Fw::Logger::log("[Cam] format.size=%u\n", (unsigned)format.size);

    // Static buffer: fully initialized, never released
    memset(&jpeg_vbuf, 0, sizeof(jpeg_vbuf));
    jpeg_vbuf.buffer = jpeg_mem;
    jpeg_vbuf.size   = JPEG_BUF_SIZE;
    jpeg_vbuf.type   = VIDEO_BUF_TYPE_OUTPUT;

    CP(2);
    ret = video_enqueue(camera, &jpeg_vbuf);
    if (ret < 0) {
        this->log_WARNING_HI_CaptureFailed(Fw::LogStringArg("enqueue"));
        this->cmdResponse_out(opCode, cmdSeq, result);
        return;
    }

    CP(3);
    ret = video_stream_start(camera, VIDEO_BUF_TYPE_OUTPUT);
    if (ret < 0) {
        this->log_WARNING_HI_CaptureFailed(Fw::LogStringArg("stream_start"));
        this->cmdResponse_out(opCode, cmdSeq, result);
        return;
    }

    CP(4);
    int64_t t0 = k_uptime_get();
    ret = -EAGAIN;
    for (int i = 0; i < 60 && ret == -EAGAIN; i++) {      // about 3 s
        ret = video_dequeue(camera, &captured, K_NO_WAIT);
        if (ret == -EAGAIN) {
            size_t wq = 0;
            k_thread_stack_space_get(&k_sys_work_q.thread, &wq);
            Fw::Logger::log("[Cam] t=%d ms workq unused=%u\n",
                            (int)(k_uptime_get() - t0), (unsigned)wq);
            k_msleep(50);
        }
    }
    CP(5);
    const uint32_t got = captured ? captured->bytesused : 0;
    video_stream_stop(camera, VIDEO_BUF_TYPE_OUTPUT);
    Fw::Logger::log("[Cam] got=%u\n", (unsigned)got);

    if (ret < 0 || captured == NULL) {
        this->log_WARNING_HI_CaptureFailed(Fw::LogStringArg("dequeue"));
        this->log_ACTIVITY_HI_has_taken(Fw::On::OFF);
        this->cmdResponse_out(opCode, cmdSeq, result);
        return;
    }

    this->log_ACTIVITY_HI_has_taken(Fw::On::ON);
    Fw::Logger::log("[Cam] bytesused=%u\n", (unsigned)captured->bytesused);

    CP(6);
    if (this->isConnected_imageOut_OutputPort(0) && captured->bytesused > 0) {
        Fw::Buffer fwBuf(captured->buffer, captured->bytesused);
        this->imageOut_out(0, fwBuf);
        this->log_ACTIVITY_HI_ImageSent(captured->bytesused);
        result = Fw::CmdResponse::OK;
    } else {
        this->log_WARNING_HI_CaptureFailed(Fw::LogStringArg("send (port unconnected or empty)"));
    }

    // No release_buffer: the buffer is static
    this->cmdResponse_out(opCode, cmdSeq, result);
}

}  // namespace FprimeZephyrReference