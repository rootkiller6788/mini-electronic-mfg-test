/**
 * test_jtag_chain.c -- Tests for multi-device JTAG chain operations
 */

#include "jtag_chain.h"
#include "jtag_instructions.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static int tests_run = 0, tests_passed = 0;
#define TEST(n) do{tests_run++;printf("  TEST %s ... ",n);}while(0)
#define PASS() do{tests_passed++;printf("PASS\n");}while(0)

static void t_chain_init(void) {
    TEST("Chain initialization");
    JtagChain chain;
    int rc = jtag_chain_init(&chain, 3, "TestChain");
    assert(rc == JTAG_OK);
    assert(chain.num_devices == 3);
    assert(chain.devices != NULL);
    assert(strcmp(chain.chain_name, "TestChain") == 0);
    assert(!chain.chain_configured);
    jtag_chain_destroy(&chain);
    PASS();
}

static void t_chain_add_device(void) {
    TEST("Add device to chain");
    JtagChain chain;
    jtag_chain_init(&chain, 3, NULL);

    /* Create test devices */
    JtagDevice dev0;
    jtag_device_init(&dev0, 0x00000001, 4, 32, 0);
    JtagDevice dev1;
    jtag_device_init(&dev1, 0x00000001, 4, 16, 0);

    assert(jtag_chain_add_device(&chain, &dev0, 0) == JTAG_OK);
    assert(jtag_chain_add_device(&chain, &dev1, 1) == JTAG_OK);
    assert(chain.chain_configured);

    /* Out of bounds position */
    assert(jtag_chain_add_device(&chain, &dev0, 5) == JTAG_ERR_BSR_BOUNDS);

    jtag_device_destroy(&dev0);
    jtag_device_destroy(&dev1);
    jtag_chain_destroy(&chain);
    PASS();
}

static void t_bit_lengths(void) {
    TEST("Chain bit length computation");
    JtagChain chain;
    jtag_chain_init(&chain, 2, NULL);
    JtagDevice d0, d1;
    jtag_device_init(&d0, 0x00000001, 4, 32, 0);
    jtag_device_init(&d1, 0x00000001, 8, 16, 0);
    jtag_chain_add_device(&chain, &d0, 0);
    jtag_chain_add_device(&chain, &d1, 1);

    jtag_chain_compute_bit_lengths(&chain);
    /* IR: 4 + 8 = 12 bits; DR: max(32,32) + max(32,16) = 64 bits */
    assert(chain.total_ir_bits == 12);
    assert(chain.total_dr_bits >= 64);

    jtag_device_destroy(&d0);
    jtag_device_destroy(&d1);
    jtag_chain_destroy(&chain);
    PASS();
}

static void t_bypass_optimization(void) {
    TEST("BYPASS all except target");
    JtagChain chain;
    jtag_chain_init(&chain, 3, NULL);
    JtagDevice devs[3];
    for (int i = 0; i < 3; i++) {
        jtag_device_init(&devs[i], 0x00000001, 4, 32, 0);
        jtag_chain_add_device(&chain, &devs[i], i);
    }

    jtag_chain_bypass_all_except(&chain, 1);
    uint32_t bits = jtag_chain_bits_for_target(&chain, 1);
    /* 2 bypassed (1 bit each) + 1 target (32 bits) = 34 bits */
    assert(bits == 34);

    for (int i = 0; i < 3; i++) jtag_device_destroy(&devs[i]);
    jtag_chain_destroy(&chain);
    PASS();
}

static void t_optimize_order(void) {
    TEST("Chain order optimization");
    JtagChain chain;
    jtag_chain_init(&chain, 3, NULL);
    JtagDevice d_small, d_med, d_large;
    jtag_device_init(&d_small, 0x01, 4, 8, 0);
    jtag_device_init(&d_med,   0x01, 4, 32, 0);
    jtag_device_init(&d_large, 0x01, 4, 64, 0);
    jtag_chain_add_device(&chain, &d_small, 0);
    jtag_chain_add_device(&chain, &d_med,   1);
    jtag_chain_add_device(&chain, &d_large, 2);

    jtag_chain_optimize_order(&chain);
    /* Largest BSR should be first */
    assert(chain.devices[0].bsr_length >= chain.devices[1].bsr_length);

    jtag_device_destroy(&d_small);
    jtag_device_destroy(&d_med);
    jtag_device_destroy(&d_large);
    jtag_chain_destroy(&chain);
    PASS();
}

static void t_ijtag_network(void) {
    TEST("IJTAG (IEEE 1687) SIB network");
    IjtagNetwork net;
    assert(jtag_1687_init_network(&net, 5) == JTAG_OK);
    assert(net.num_nodes == 5);

    IjtagNode sib_root = {0, IJTAG_SIB, 0, 1, "ROOT_SIB", NULL, 0};
    assert(jtag_1687_add_node(&net, &sib_root) == JTAG_OK);
    assert(net.root_sib_id == 0);

    IjtagNode tdr = {1, IJTAG_TDR, 0, 32, "TEMP_SENSOR", NULL, 0};
    assert(jtag_1687_add_node(&net, &tdr) == JTAG_OK);

    /* Open path to TDR */
    assert(jtag_1687_open_path(&net, 1) == JTAG_OK);
    assert(net.network_active);

    /* Write and read instrument */
    uint32_t data = 0xDEADBEEF;
    assert(jtag_1687_write_instrument(&net, 1, &data, 32) == JTAG_OK);
    uint32_t readback = 0;
    assert(jtag_1687_read_instrument(&net, 1, &readback, 32) == JTAG_OK);
    assert(readback == 0xDEADBEEF);

    jtag_1687_destroy_network(&net);
    PASS();
}

static void t_null_safety(void) {
    TEST("Chain NULL pointer safety");
    jtag_chain_destroy(NULL);
    assert(jtag_chain_init(NULL, 1, NULL) == JTAG_ERR_NULL_DEVICE);

    JtagChain chain;
    jtag_chain_init(&chain, 1, NULL);
    assert(jtag_chain_add_device(&chain, NULL, 0) == JTAG_ERR_NULL_DEVICE);
    jtag_chain_compute_bit_lengths(NULL);
    jtag_chain_reset(NULL);
    assert(jtag_chain_bits_for_target(NULL, 0) == 0);
    jtag_chain_destroy(&chain);
    PASS();
}

int main(void) {
    printf("=== test_jtag_chain ===\n");
    t_chain_init(); t_chain_add_device(); t_bit_lengths();
    t_bypass_optimization(); t_optimize_order(); t_ijtag_network();
    t_null_safety();
    printf("\n=== %d/%d passed ===\n", tests_passed, tests_run);
    return (tests_passed == tests_run) ? 0 : 1;
}
