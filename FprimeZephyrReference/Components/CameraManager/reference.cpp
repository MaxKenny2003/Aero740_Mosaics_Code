#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <zephyr/drivers/uart.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>
#include <zephyr/sys/byteorder.h>
#include <zephyr/video/video.h>

#define PHOTO_WIDTH 320
#define PHOTO_HEIGHT 240
#define PHOTO_MAGIC "PICJPG01"

static const struct device *const camera = DEVICE_DT_GET(DT_NODELABEL(arducam));
static const struct device *const serial = DEVICE_DT_GET(DT_CHOSEN(zephyr_console));

static void wait_for_capture_request(void)
{
	uint8_t input;

	while (true) {
		if (uart_poll_in(serial, &input) == 0 && input == 'C') {
			return;
		}
		k_sleep(K_MSEC(10));
	}
}

static void send_bytes(const uint8_t *bytes, size_t length)
{
	for (size_t i = 0; i < length; i++) {
		uart_poll_out(serial, bytes[i]);
		if ((i + 1) % 16 == 0) {
			k_sleep(K_MSEC(2));
		}
	}
}

static int release_buffer(struct video_buffer *buffer)
{
	int ret = video_buffer_release(buffer);

	if (ret < 0) {
		printk("Could not release camera buffer: %d\n", ret);
	}

	return ret;
}

int main(void)
{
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
		return 0;
	}
	if (!device_is_ready(serial)) {
		printk("USB serial console is not ready\n");
		return 0;
	}

	ret = video_set_format(camera, &format);
	if (ret < 0) {
		printk("Could not set JPEG format: %d\n", ret);
		return 0;
	}

	buffer = video_buffer_alloc(format.size, K_NO_WAIT);
	if (buffer == NULL) {
		printk("Could not allocate %u-byte camera buffer\n", format.size);
		return 0;
	}
	buffer->type = VIDEO_BUF_TYPE_OUTPUT;

	printk("Camera ready. Run the laptop receiver to capture a %ux%u JPEG.\n",
	       format.width, format.height);
	wait_for_capture_request();

	ret = video_enqueue(camera, buffer);
	if (ret < 0) {
		printk("Could not queue camera buffer: %d\n", ret);
		release_buffer(buffer);
		return 0;
	}

	ret = video_stream_start(camera, VIDEO_BUF_TYPE_OUTPUT);
	if (ret < 0) {
		printk("Could not start camera: %d\n", ret);
		return 0;
	}

	ret = video_dequeue(camera, &captured_buffer, K_SECONDS(30));
	if (ret < 0) {
		int stop_ret = video_stream_stop(camera, VIDEO_BUF_TYPE_OUTPUT);

		if (stop_ret < 0) {
			printk("Could not stop camera after capture failure: %d\n", stop_ret);
		}
		printk("Camera capture failed: %d\n", ret);
		return 0;
	}
	if (captured_buffer == NULL) {
		ret = video_stream_stop(camera, VIDEO_BUF_TYPE_OUTPUT);
		if (ret < 0) {
			printk("Could not stop camera after empty capture: %d\n", ret);
		}
		printk("Camera returned an empty buffer\n");
		return 0;
	}
	buffer = captured_buffer;

	ret = video_stream_stop(camera, VIDEO_BUF_TYPE_OUTPUT);
	if (ret < 0) {
		printk("Could not stop camera: %d\n", ret);
		release_buffer(buffer);
		return 0;
	}

	image_size = buffer->bytesused;
	if (buffer->bytesused < 4 || buffer->bytesused > buffer->size ||
	    buffer->buffer[0] != 0xff || buffer->buffer[1] != 0xd8) {
		printk("Invalid JPEG start: %u bytes, start %02x %02x\n",
		       buffer->bytesused, buffer->buffer[0], buffer->buffer[1]);
		release_buffer(buffer);
		return 0;
	}

	image_size = 0;
	for (uint32_t i = 2; i + 1 < buffer->bytesused; i++) {
		if (buffer->buffer[i] == 0xff && buffer->buffer[i + 1] == 0xd9) {
			image_size = i + 2;
			break;
		}
	}
	if (image_size == 0) {
		uint8_t start0 = 0;
		uint8_t start1 = 0;
		uint8_t end0 = 0;
		uint8_t end1 = 0;

		if (buffer->bytesused >= 2 && buffer->bytesused <= buffer->size) {
			start0 = buffer->buffer[0];
			start1 = buffer->buffer[1];
			end0 = buffer->buffer[buffer->bytesused - 2];
			end1 = buffer->buffer[buffer->bytesused - 1];
		}
		printk("JPEG end marker not found: %u bytes, start %02x %02x, end %02x %02x\n",
		       buffer->bytesused, start0, start1, end0, end1);
		release_buffer(buffer);
		return 0;
	}
	if (image_size < buffer->bytesused) {
		printk("Ignoring %u padding bytes after JPEG\n", buffer->bytesused - image_size);
	}

	k_sleep(K_MSEC(10));
	sys_put_le32(image_size, length_bytes);
	send_bytes((const uint8_t *)PHOTO_MAGIC, sizeof(PHOTO_MAGIC) - 1);
	send_bytes(length_bytes, sizeof(length_bytes));
	send_bytes(buffer->buffer, image_size);
	k_sleep(K_MSEC(10));

	ret = release_buffer(buffer);
	if (ret < 0) {
		return 0;
	}
	printk("Photo sent over USB serial (%u bytes)\n", image_size);

	return 0;
}
