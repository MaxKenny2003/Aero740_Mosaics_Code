module FprimeZephyrReference {
    @ A basic Udp component

    port UdpData(num: U32)
    passive component Udp {

        ##############################################################################
        #### Uncomment the following examples to start customizing your component ####
        ##############################################################################
        sync command testUdp(any_num: U32)

        event sent_out_message(num: U32) severity activity high id 1 \
                format "Udp sent out: {}"

        sync input port data: UdpData
        # @ Example async command
        # async command COMMAND_NAME(param_name: U32)

        # @ Example telemetry counter
        # telemetry ExampleCounter: U64

        # @ Example event
        # event ExampleStateEvent(example_state: Fw.On) severity activity high id 0 format "State set to {}"

        # @ Example port: receiving calls from the rate group
        # sync input port run: Svc.Sched

        # @ Example parameter
        # param PARAMETER_NAME: U32

        ###############################################################################
        # Standard AC Ports: Required for Channels, Events, Commands, and Parameters  #
        ###############################################################################
        @ Port for requesting the current time
        time get port timeCaller

        @ Enables command handling
        import Fw.Command

        @ Enables event handling
        import Fw.Event

    }
}
