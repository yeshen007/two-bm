#include "utils.h"


static __inline int alt_printf(const char *format, ...){return 0;}

// Verify the FPGA Setup
/////////////////////////
ALT_STATUS_CODE test_fpga_setup(void)
{
    ALT_STATUS_CODE status = ALT_E_SUCCESS;

    // Verify power is on
    if (status == ALT_E_SUCCESS)
    {
        if (alt_fpga_state_get() == ALT_FPGA_STATE_POWER_OFF)
        {
            //alt_printf("ERROR: FPGA Monitor reports FPGA is powered off.\n");
            status = ALT_E_ERROR;
        }
    }

    // Take control of the FPGA CB
    if (status == ALT_E_SUCCESS)
    {
        status = alt_fpga_control_enable();
    }

    return status;
}



ALT_STATUS_CODE test_bridge_setup(ALT_BRIDGE_t bridge)
{
    ALT_STATUS_CODE status = ALT_E_SUCCESS;

    if (status == ALT_E_SUCCESS)
    {
        status = alt_bridge_init(bridge, NULL, NULL);
    }

    if (status == ALT_E_SUCCESS)
    {
        status = alt_addr_space_remap(ALT_ADDR_SPACE_MPU_ZERO_AT_BOOTROM,
                                      ALT_ADDR_SPACE_NONMPU_ZERO_AT_OCRAM,
                                      ALT_ADDR_SPACE_H2F_ACCESSIBLE,
                                      ALT_ADDR_SPACE_LWH2F_ACCESSIBLE);
    }

//    if (status == ALT_E_SUCCESS)
//    {
//        alt_printf("INFO: Setup of Bridge [%d] successful.\n\n", (int)bridge);
//    }
//    else
//    {
//        alt_printf("ERROR: Setup of Bridge [%d] return non-SUCCESS %d.\n\n", (int)bridge, (int)status);
//    }

    return status;
}



//
// Initializes and enables the 16550 UART. It uses the following
// settings:
//  - 8-N-1
//  - 115200 baud
//
// Also initializes the UART buffer.
//
ALT_STATUS_CODE socfpga_16550_start(ALT_16550_HANDLE_t * handle,
                                    ALT_16550_DEVICE_t device,
                                    void * location, alt_freq_t frequency,
                                    const char * name,
                                    ALT_16550_BUFFER_t * buffer, ALT_INT_INTERRUPT_t int_id, uint32_t int_target)
{
    ALT_STATUS_CODE status = ALT_E_SUCCESS;

    // Initialize the UART
    if (status == ALT_E_SUCCESS)
    {
        status = alt_16550_init(device, location, frequency, handle);
        if (status != ALT_E_SUCCESS)
        {
            alt_printf("ERROR: alt_16550_init(device=[%s]) failed.\n", name);
        }
    }

    // Configure for 8-N-1.
    // This is not really needed as the default configuration is 8-N-1.
    if (status == ALT_E_SUCCESS)
    {
        status = alt_16550_line_config_set(handle, ALT_16550_DATABITS_8,
                                                   ALT_16550_PARITY_DISABLE,
                                                   ALT_16550_STOPBITS_1);
        if (status != ALT_E_SUCCESS)
        {
            alt_printf("ERROR: alt_16550_line_config_set(handle=[%s]) failed.\n", name);
        }
    }

    // Configure for 57600 baud.
    // This is not really needed as the default configuration is 57600.
    if (status == ALT_E_SUCCESS)
    {
        status = alt_16550_baudrate_set(handle, ALT_16550_BAUDRATE_115200);
        if (status != ALT_E_SUCCESS)
        {
            alt_printf("ERROR: alt_16550_baudrate_set(handle=[%s], 57600) failed.\n", name);
        }
    }

    if(status == ALT_E_SUCCESS)
	{
    	status = alt_16550_fifo_enable(handle);
    	if (status != ALT_E_SUCCESS)
		{
			alt_printf("ERROR: alt_16550_fifo_enable() failed.\n");
		}
	}

    // Configure the buffering
//    if (status == ALT_E_SUCCESS)
//    {
//        status = alt_16550_buffer_init(buffer, handle, int_id, int_target);
//    }
//    if (status == ALT_E_SUCCESS)
//    {
//        status = alt_16550_buffer_echo_enable(buffer, true, 0);
//    }

    // Enable the UART
    if (status == ALT_E_SUCCESS)
    {
        status = alt_16550_enable(handle);
        if (status != ALT_E_SUCCESS)
        {
            alt_printf("ERROR: alt_16550_enable(handle=[%s]) failed.\n", name);
        }
    }

    return status;
}

//
// Disables and uninitializes the 16550 UART.
//
void socfpga_16550_stop(ALT_16550_HANDLE_t * handle,
                        const char * name,
                        ALT_16550_BUFFER_t * buffer, ALT_INT_INTERRUPT_t int_id)
{
    // Disable the UART
    if (alt_16550_disable(handle) != ALT_E_SUCCESS)
    {
        alt_printf("WARN: alt_16550_disable(handle=[%s]) failed.\n", name);
    }

    // Disable the buffering
    if (alt_16550_buffer_uninit(buffer, int_id) != ALT_E_SUCCESS)
    {
        alt_printf("WARN: alt_16550_buffer_uninit(handle=[%s]) failed.\n", name);
    }

    // Uninitialize the UART
    if (alt_16550_uninit(handle) != ALT_E_SUCCESS)
    {
        alt_printf("WARN: alt_16550_uninit(handle=[%s]) failed.\n", name);
    }
}







