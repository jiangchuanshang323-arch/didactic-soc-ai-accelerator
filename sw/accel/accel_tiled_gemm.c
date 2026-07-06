#include "accel_tiled_gemm.h"

#include "accel_gemm_data.h"

enum {
  ACCEL_TILE_M_CAP = 16,
  ACCEL_TILE_N_CAP = 16,
  ACCEL_TILE_K_CAP = 16,
};

void accel_clear_accum(volatile uint32_t accum[ACC_M * ACC_N]) {
  for (uint32_t idx = 0; idx < (ACC_M * ACC_N); idx++) {
    accum[idx] = 0u;
  }
}

#include "accel_regs.h"

accel_tile_status_t accel_run_tiled_gemm(volatile uint32_t accum[ACC_M * ACC_N],
                                         accel_perf_t *perf) {
  accel_clear_accum(accum);

  if (perf) {
    perf->compute_cycles = 0u;
    perf->apb_writes     = 0u;
    perf->apb_reads      = 0u;
  }

  const uint32_t tile_m_cap = accel_min_u32(ACCEL_TILE_M_CAP, ACC_M);
  const uint32_t tile_n_cap = accel_min_u32(ACCEL_TILE_N_CAP, ACC_N);
  const uint32_t tile_k_cap = accel_min_u32(ACCEL_TILE_K_CAP, ACC_K);

  #define MAX_TILES 64
  static accel_tile_t tiles[MAX_TILES];
  uint32_t num_tiles = 0;

  for (uint32_t m0 = 0; m0 < ACC_M; m0 += tile_m_cap) {
    for (uint32_t n0 = 0; n0 < ACC_N; n0 += tile_n_cap) {
      for (uint32_t k0 = 0; k0 < ACC_K; k0 += tile_k_cap) {
        if (num_tiles < MAX_TILES) {
          tiles[num_tiles++] = (accel_tile_t){
              .m0 = m0,
              .n0 = n0,
              .k0 = k0,
              .m = accel_min_u32(tile_m_cap, ACC_M - m0),
              .n = accel_min_u32(tile_n_cap, ACC_N - n0),
              .k = accel_min_u32(tile_k_cap, ACC_K - k0),
          };
        }
      }
    }
  }

  if (num_tiles == 0) {
    return ACCEL_TILE_OK;
  }

  REG_PERF_CTRL = PERF_CLEAR_BIT;

  // Pre-load Tile 0 into Bank 0
  MAT_AB_CTRL = (0u << 4) | (0u << 3);
  MAT_AB_CTRL = (0u << 4) | (0u << 3) | MAT_CTRL_RESET_BIT;
  MAT_C_CTRL  = (0u << 4) | (0u << 3);
  MAT_C_CTRL  = (0u << 4) | (0u << 3) | MAT_CTRL_RESET_BIT;

  REG_M_DIM = tiles[0].m;
  REG_N_DIM = tiles[0].n;
  REG_K_DIM = tiles[0].k;

  write_a_tile(&tiles[0]);
  write_b_tile(&tiles[0]);

  REG_CTRL = CTRL_START_BIT;

  for (uint32_t t = 0; t < num_tiles; t++) {
    uint32_t cur_bank = t % 2;
    uint32_t next_bank = (t + 1) % 2;

    if (t + 1 < num_tiles) {
      MAT_AB_CTRL = (cur_bank << 4) | (next_bank << 3);
      MAT_AB_CTRL = (cur_bank << 4) | (next_bank << 3) | MAT_CTRL_RESET_BIT;
      
      REG_M_DIM = tiles[t + 1].m;
      REG_N_DIM = tiles[t + 1].n;
      REG_K_DIM = tiles[t + 1].k;

      write_a_tile(&tiles[t + 1]);
      write_b_tile(&tiles[t + 1]);
    }

    if (!wait_done()) {
      return ACCEL_TILE_TIMEOUT;
    }

    if (perf) {
      perf->compute_cycles += REG_PERF_CYCLES;
      perf->apb_writes     += REG_PERF_APB_WRITES;
      perf->apb_reads      += REG_PERF_APB_READS;
      REG_PERF_CTRL = PERF_CLEAR_BIT;
    }

    REG_STATUS = STATUS_DONE_BIT;

    if (t + 1 < num_tiles) {
      MAT_AB_CTRL = (next_bank << 4) | (next_bank << 3);
      
      // Reset next_bank of C buffer before starting next tile computation on it
      MAT_C_CTRL = (next_bank << 4) | (next_bank << 3);
      MAT_C_CTRL = (next_bank << 4) | (next_bank << 3) | MAT_CTRL_RESET_BIT;
      
      // Point APB back to cur_bank to read current tile's output
      MAT_C_CTRL = (next_bank << 4) | (cur_bank << 3);
      
      REG_CTRL = CTRL_START_BIT;
    } else {
      MAT_C_CTRL = (cur_bank << 4) | (cur_bank << 3);
      MAT_C_CTRL = (cur_bank << 4) | (cur_bank << 3) | MAT_CTRL_RESET_BIT;
    }

    volatile uint32_t *p_row = &accum[tiles[t].m0 * ACC_N + tiles[t].n0];
    for (uint32_t i = 0; i < tiles[t].m; i++) {
      volatile uint32_t *p = p_row;
      for (uint32_t j = 0; j < tiles[t].n; j++) {
        uint32_t val = MAT_C_DATA;
        *p = *p + val;
        p++;
      }
      p_row += ACC_N;
    }
  }

  return ACCEL_TILE_OK;
}

uint32_t accel_count_mismatches(volatile uint32_t accum[ACC_M * ACC_N]) {
  uint32_t mismatches = 0u;
  for (uint32_t idx = 0; idx < (ACC_M * ACC_N); idx++) {
    if ((int32_t)accum[idx] != accel_golden[idx]) {
      mismatches++;
    }
  }
  return mismatches;
}