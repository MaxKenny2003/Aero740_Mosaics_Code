module FprimeZephyrReference {
    @ Component for F Prime FSW framework.
    active component CameraManager {

        @ Take a picture and send it over the image port
        async command TakePicture()

        @ Emitted with the result of the last capture
        event has_taken($state: Fw.On) \
            severity activity high \
            format "Photo taken: {}"

        @ Capture or send failed
        event CaptureFailed(stage: string size 40) \
            severity warning high \
            format "Camera capture failed at: {}"

        @ Image handed to the network component
        event ImageSent(bytes: U32) \
            severity activity high \
            format "Image sent downstream: {} bytes"

        @ Image bytes out. Must be wired to a SYNC input port (see Udp.sendImage)
        @ because the buffer is released as soon as this call returns.
        output port imageOut: Fw.BufferSend

        # Standard ports
        command recv port cmdIn
        command reg port cmdRegOut
        command resp port cmdResponseOut
        event port logOut
        text event port logTextOut
        time get port timeCaller


    }
}