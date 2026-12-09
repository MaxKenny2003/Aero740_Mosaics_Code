module FprimeZephyrReference {
    @ A basic Udp component
    passive component Udp {

        ##############################################################################
        #### Uncomment the following examples to start customizing your component ####
        ##############################################################################
        sync command testUdp(any_num: U32)

        event sent_out_message(num: U32) severity activity high id 1 \
                format "Udp sent out: {}"


        # Send the data over Udp
        sync input port sendData: Fw.BufferSend

        # Buffer stuff
        output port toDriver: Drv.ByteStreamSend
        output port bufferAllocate: Fw.BufferGet
        output port bufferDeallocate: Fw.BufferSend
        

        sync input port run: Svc.Sched

        telemetry DieTemp: F32 format "{.1f} C"

        # Camera Stuff
        @ Image bytes in. SYNC so the sender can free the buffer when the call returns
        sync input port sendImage: Fw.BufferSend

        event ImageSent(imageId: U16, bytes: U32, chunks: U16) \
            severity activity high \
            format "UDP image {} sent: {} bytes in {} packets"

        event ImageSendFailed(imageId: U16, chunk: U16) \
            severity warning high \
            format "UDP image {} failed at packet {}"
        ###############################################################################
        # Standard AC Ports: Required for Channels, Events, Commands, and Parameters  #
        ###############################################################################
        @ Port for requesting the current time
        time get port timeCaller

        @ Enables command handling
        import Fw.Command

        @ Enables event handling
        import Fw.Event

        telemetry port tlmOut
    }
}
