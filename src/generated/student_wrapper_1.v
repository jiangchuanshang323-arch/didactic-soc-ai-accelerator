//-----------------------------------------------------------------------------
// File          : student_wrapper_1.v
// Description   : Stubbed version to save FPGA resources
//-----------------------------------------------------------------------------

module student_wrapper_1 #(
    parameter                              APB_DW           = 32,
    parameter                              APB_AW           = 32,
    parameter                              NUM_GPIO         = 16
) (
    // Interface: APB
    input  logic         [31:0]         PADDR,
    input  logic                        PENABLE,
    input  logic                        PSEL,
    input  logic         [3:0]          PSTRB,
    input  logic         [31:0]         PWDATA,
    input  logic                        PWRITE,
    output logic         [31:0]         PRDATA,
    output logic                        PREADY,
    output logic                        PSLVERR,

    // Interface: Clock
    input  logic                        clk_in,

    // Interface: IRQ
    output logic                        irq,

    // Interface: pmod_gpio
    input  logic         [15:0]         pmod_gpi,
    output logic         [15:0]         pmod_gpio_oe,
    output logic         [15:0]         pmod_gpo,

    // These ports are not in any interface
    input  logic                        clk_en,
    input  logic                        irq_en,
    input  logic                        reset_n
);

    assign PRDATA       = 32'b0;
    assign PREADY       = 1'b1;
    assign PSLVERR      = 1'b0;
    assign irq          = 1'b0;
    assign pmod_gpio_oe = 16'b0;
    assign pmod_gpo      = 16'b0;

endmodule
