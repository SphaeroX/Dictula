/* Erzeugt von tools/scripts/gen_proto_vectors.py – nicht von Hand ändern. */
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
typedef struct { const char *name; bool valid; uint8_t type; uint16_t seq;
  const uint8_t *bytes; size_t len; const uint8_t *payload; size_t plen; } proto_vec_t;
static const uint8_t pv_hello_req[] = {209,199,1,1,1,0,0,0,211,60,66,255};
static const uint8_t pv_hello_req_pl[] = {0};
static const uint8_t pv_hello_resp[] = {209,199,1,129,1,0,19,0,0,1,8,0,0,0,4,0,0,0,64,226,1,0,2,0,0,16,0,96,140,184,107};
static const uint8_t pv_hello_resp_pl[] = {0,1,8,0,0,0,4,0,0,0,64,226,1,0,2,0,0,16,0};
static const uint8_t pv_set_time_req[] = {209,199,1,2,2,0,8,0,123,174,87,56,162,1,0,0,213,166,208,83};
static const uint8_t pv_set_time_req_pl[] = {123,174,87,56,162,1,0,0};
static const uint8_t pv_status_req[] = {209,199,1,3,3,0,0,0,56,167,139,47};
static const uint8_t pv_status_req_pl[] = {0};
static const uint8_t pv_status_resp[] = {209,199,1,131,3,0,17,0,0,0,16,171,0,85,15,15,0,0,255,16,14,0,0,5,1,120,152,62,135};
static const uint8_t pv_status_resp_pl[] = {0,0,16,171,0,85,15,15,0,0,255,16,14,0,0,5,1};
static const uint8_t pv_list_req[] = {209,199,1,4,4,0,5,0,0,0,0,0,16,153,160,129,177};
static const uint8_t pv_list_req_pl[] = {0,0,0,0,16};
static const uint8_t pv_list_resp[] = {209,199,1,132,4,0,66,0,0,2,7,0,0,0,182,169,1,0,241,11,0,0,3,0,0,0,50,239,0,0,192,120,16,107,0,2,56,1,30,0,0,0,12,0,0,0,40,0,0,0,1,0,0,0,4,0,0,0,0,0,0,0,0,0,0,0,1,0,0,0,1,0,0,0,107,210,94,100};
static const uint8_t pv_list_resp_pl[] = {0,2,7,0,0,0,182,169,1,0,241,11,0,0,3,0,0,0,50,239,0,0,192,120,16,107,0,2,56,1,30,0,0,0,12,0,0,0,40,0,0,0,1,0,0,0,4,0,0,0,0,0,0,0,0,0,0,0,1,0,0,0,1,0,0,0};
static const uint8_t pv_read_req[] = {209,199,1,5,5,0,10,0,7,0,0,0,0,8,0,0,0,8,201,58,183,195};
static const uint8_t pv_read_req_pl[] = {7,0,0,0,0,8,0,0,0,8};
static const uint8_t pv_read_resp[] = {209,199,1,133,5,0,25,0,0,7,0,0,0,0,8,0,0,0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,159,153,81,71};
static const uint8_t pv_read_resp_pl[] = {0,7,0,0,0,0,8,0,0,0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15};
static const uint8_t pv_commit_req[] = {209,199,1,6,6,0,8,0,7,0,0,0,38,57,244,203,29,186,251,200};
static const uint8_t pv_commit_req_pl[] = {7,0,0,0,38,57,244,203};
static const uint8_t pv_commit_crc_mismatch_resp[] = {209,199,1,134,6,0,1,0,4,129,120,29,122};
static const uint8_t pv_commit_crc_mismatch_resp_pl[] = {4};
static const uint8_t pv_discard_req[] = {209,199,1,7,7,0,4,0,12,0,0,0,54,154,171,179};
static const uint8_t pv_discard_req_pl[] = {12,0,0,0};
static const uint8_t pv_config_set_req[] = {209,199,1,9,8,0,6,0,1,0,220,5,0,0,153,234,144,239};
static const uint8_t pv_config_set_req_pl[] = {1,0,220,5,0,0};
static const uint8_t pv_unknown_cmd_resp[] = {209,199,1,213,9,0,1,0,1,134,97,61,2};
static const uint8_t pv_unknown_cmd_resp_pl[] = {1};
static const uint8_t pv_seq_max[] = {209,199,1,3,255,255,0,0,202,58,163,93};
static const uint8_t pv_seq_max_pl[] = {0};
static const uint8_t pv_ota_begin_req[] = {209,199,1,16,20,0,36,0,64,66,15,0,64,202,40,73,186,202,151,95,124,232,149,148,209,113,255,229,233,44,206,168,199,149,41,183,42,190,28,51,96,174,218,61,87,212,222,189};
static const uint8_t pv_ota_begin_req_pl[] = {64,66,15,0,64,202,40,73,186,202,151,95,124,232,149,148,209,113,255,229,233,44,206,168,199,149,41,183,42,190,28,51,96,174,218,61};
static const uint8_t pv_ota_begin_resume_resp[] = {209,199,1,144,20,0,5,0,0,0,32,0,0,255,156,251,240};
static const uint8_t pv_ota_begin_resume_resp_pl[] = {0,0,32,0,0};
static const uint8_t pv_ota_data_req[] = {209,199,1,17,21,0,20,0,0,32,0,0,0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,8,45,130,211};
static const uint8_t pv_ota_data_req_pl[] = {0,32,0,0,0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15};
static const uint8_t pv_ota_data_resp[] = {209,199,1,145,21,0,5,0,0,16,32,0,0,29,180,91,88};
static const uint8_t pv_ota_data_resp_pl[] = {0,16,32,0,0};
static const uint8_t pv_ota_data_bad_offset_resp[] = {209,199,1,145,22,0,5,0,2,16,32,0,0,184,219,22,27};
static const uint8_t pv_ota_data_bad_offset_resp_pl[] = {2,16,32,0,0};
static const uint8_t pv_ota_end_req[] = {209,199,1,18,23,0,0,0,194,217,112,173};
static const uint8_t pv_ota_end_req_pl[] = {0};
static const uint8_t pv_ota_end_crc_mismatch_resp[] = {209,199,1,146,23,0,1,0,4,62,134,218,191};
static const uint8_t pv_ota_end_crc_mismatch_resp_pl[] = {4};
static const uint8_t pv_ota_abort_req[] = {209,199,1,19,24,0,0,0,36,224,115,200};
static const uint8_t pv_ota_abort_req_pl[] = {0};
static const uint8_t pv_battery_full_req[] = {209,199,1,10,25,0,0,0,178,114,63,29};
static const uint8_t pv_battery_full_req_pl[] = {0};
static const uint8_t pv_battery_full_resp[] = {209,199,1,138,25,0,2,0,0,100,210,84,225,65};
static const uint8_t pv_battery_full_resp_pl[] = {0,100};
static const uint8_t pv_unpair_req[] = {209,199,1,11,26,0,0,0,236,244,234,50};
static const uint8_t pv_unpair_req_pl[] = {0};
static const uint8_t pv_unpair_resp[] = {209,199,1,139,26,0,1,0,0,197,213,254,100};
static const uint8_t pv_unpair_resp_pl[] = {0};
static const uint8_t pv_note_close_req[] = {209,199,1,12,27,0,0,0,153,79,118,56};
static const uint8_t pv_note_close_req_pl[] = {0};
static const uint8_t pv_note_close_resp[] = {209,199,1,140,27,0,1,0,0,205,204,155,68};
static const uint8_t pv_note_close_resp_pl[] = {0};
static const uint8_t pv_note_close_busy_resp[] = {209,199,1,140,27,0,1,0,5,66,56,241,52};
static const uint8_t pv_note_close_busy_resp_pl[] = {5};
static const uint8_t pv_bad_crc[] = {209,199,1,5,10,0,10,0,7,0,0,0,0,0,0,0,64,0,201,2,241,90};
static const uint8_t pv_bad_version[] = {209,199,2,1,11,0,0,0,25,174,107,22};
static const uint8_t pv_len_over_max[] = {209,199,1,1,12,0,1,16,14,228,40,13};
static const uint8_t pv_truncated[] = {209,199,1,1,13,0,3,0,97,98,99,179,131};
static const proto_vec_t proto_vectors[] = {
 {"hello_req", true, 1, 1, pv_hello_req, 12, pv_hello_req_pl, 0},
 {"hello_resp", true, 129, 1, pv_hello_resp, 31, pv_hello_resp_pl, 19},
 {"set_time_req", true, 2, 2, pv_set_time_req, 20, pv_set_time_req_pl, 8},
 {"status_req", true, 3, 3, pv_status_req, 12, pv_status_req_pl, 0},
 {"status_resp", true, 131, 3, pv_status_resp, 29, pv_status_resp_pl, 17},
 {"list_req", true, 4, 4, pv_list_req, 17, pv_list_req_pl, 5},
 {"list_resp", true, 132, 4, pv_list_resp, 78, pv_list_resp_pl, 66},
 {"read_req", true, 5, 5, pv_read_req, 22, pv_read_req_pl, 10},
 {"read_resp", true, 133, 5, pv_read_resp, 37, pv_read_resp_pl, 25},
 {"commit_req", true, 6, 6, pv_commit_req, 20, pv_commit_req_pl, 8},
 {"commit_crc_mismatch_resp", true, 134, 6, pv_commit_crc_mismatch_resp, 13, pv_commit_crc_mismatch_resp_pl, 1},
 {"discard_req", true, 7, 7, pv_discard_req, 16, pv_discard_req_pl, 4},
 {"config_set_req", true, 9, 8, pv_config_set_req, 18, pv_config_set_req_pl, 6},
 {"unknown_cmd_resp", true, 213, 9, pv_unknown_cmd_resp, 13, pv_unknown_cmd_resp_pl, 1},
 {"seq_max", true, 3, 65535, pv_seq_max, 12, pv_seq_max_pl, 0},
 {"ota_begin_req", true, 16, 20, pv_ota_begin_req, 48, pv_ota_begin_req_pl, 36},
 {"ota_begin_resume_resp", true, 144, 20, pv_ota_begin_resume_resp, 17, pv_ota_begin_resume_resp_pl, 5},
 {"ota_data_req", true, 17, 21, pv_ota_data_req, 32, pv_ota_data_req_pl, 20},
 {"ota_data_resp", true, 145, 21, pv_ota_data_resp, 17, pv_ota_data_resp_pl, 5},
 {"ota_data_bad_offset_resp", true, 145, 22, pv_ota_data_bad_offset_resp, 17, pv_ota_data_bad_offset_resp_pl, 5},
 {"ota_end_req", true, 18, 23, pv_ota_end_req, 12, pv_ota_end_req_pl, 0},
 {"ota_end_crc_mismatch_resp", true, 146, 23, pv_ota_end_crc_mismatch_resp, 13, pv_ota_end_crc_mismatch_resp_pl, 1},
 {"ota_abort_req", true, 19, 24, pv_ota_abort_req, 12, pv_ota_abort_req_pl, 0},
 {"battery_full_req", true, 10, 25, pv_battery_full_req, 12, pv_battery_full_req_pl, 0},
 {"battery_full_resp", true, 138, 25, pv_battery_full_resp, 14, pv_battery_full_resp_pl, 2},
 {"unpair_req", true, 11, 26, pv_unpair_req, 12, pv_unpair_req_pl, 0},
 {"unpair_resp", true, 139, 26, pv_unpair_resp, 13, pv_unpair_resp_pl, 1},
 {"note_close_req", true, 12, 27, pv_note_close_req, 12, pv_note_close_req_pl, 0},
 {"note_close_resp", true, 140, 27, pv_note_close_resp, 13, pv_note_close_resp_pl, 1},
 {"note_close_busy_resp", true, 140, 27, pv_note_close_busy_resp, 13, pv_note_close_busy_resp_pl, 1},
 {"bad_crc", false, 0, 0, pv_bad_crc, 22, NULL, 0},
 {"bad_version", false, 0, 0, pv_bad_version, 12, NULL, 0},
 {"len_over_max", false, 0, 0, pv_len_over_max, 12, NULL, 0},
 {"truncated", false, 0, 0, pv_truncated, 13, NULL, 0},
};
#define PROTO_VECTOR_COUNT (sizeof proto_vectors / sizeof proto_vectors[0])
static const uint8_t pv_stream[] = {73,32,40,49,50,41,32,100,105,99,116,117,108,97,58,32,82,69,65,68,89,13,10,209,199,1,5,10,0,10,0,7,0,0,0,0,0,0,0,64,0,201,2,241,90,209,110,111,105,115,101,209,199,209,199,1,3,42,0,0,0,140,71,177,242,87,32,40,49,41,32,120,10};
#define PV_STREAM_FRAME_SEQ 42
static const uint8_t pv_entry0[] = {7,0,0,0,182,169,1,0,241,11,0,0,3,0,0,0,50,239,0,0,192,120,16,107,0,2,56,1,30,0,0,0};
#define PV_ENTRY0_INIT {.rec_id = 7u, .bytes = 108982u, .frames = 3057u, .boot_id = 3u, .rtc_ms = 61234u, .unix_s = 1796241600u, .codec = 0u, .time_flags = 2u, .preskip = 312u, .chunks = 30u, .note_off = 0u}
static const uint8_t pv_entry1[] = {12,0,0,0,40,0,0,0,1,0,0,0,4,0,0,0,0,0,0,0,0,0,0,0,1,0,0,0,1,0,0,0};
#define PV_ENTRY1_INIT {.rec_id = 12u, .bytes = 40u, .frames = 1u, .boot_id = 4u, .rtc_ms = 0u, .unix_s = 0u, .codec = 1u, .time_flags = 0u, .preskip = 0u, .chunks = 1u, .note_off = 0u}
static const uint8_t pv_entry2[] = {21,0,0,0,136,19,0,0,180,0,0,0,5,0,0,0,144,95,1,0,36,121,16,107,0,2,56,1,2,0,3,0};
#define PV_ENTRY2_INIT {.rec_id = 21u, .bytes = 5000u, .frames = 180u, .boot_id = 5u, .rtc_ms = 90000u, .unix_s = 1796241700u, .codec = 0u, .time_flags = 2u, .preskip = 312u, .chunks = 2u, .note_off = 3u}
static const uint8_t pv_hello[] = {0,1,8,0,0,0,4,0,0,0,64,226,1,0,2,0,0,16,0};
static const uint8_t pv_hello_v2[] = {0,1,20,0,0,0,4,0,0,0,64,226,1,0,2,0,0,16,1};
static const uint8_t pv_status[] = {0,0,16,171,0,85,15,15,0,0,255,16,14,0,0,5,1};
typedef struct { uint16_t key; int32_t value; uint8_t status; int32_t stored; } pv_config_t;
static const pv_config_t pv_config[] = {
 {1, 1500, 0, 1500},
 {1, 100, 0, 500},
 {1, 9000, 0, 2000},
 {2, 0, 0, 0},
 {2, 1, 0, 1},
 {2, 2, 2, 0},
 {3, 0, 0, 0},
 {3, 2, 0, 2},
 {3, 3, 2, 0},
 {3, -1, 2, 0},
 {4, 0, 0, 0},
 {4, 1, 2, 0},
 {5, 60, 0, 60},
 {5, 5, 0, 15},
 {5, 3600, 0, 600},
 {6, 10, 0, 10},
 {6, 0, 0, 0},
 {6, -5, 0, 0},
 {6, 999, 0, 60},
 {7, 24, 0, 24},
 {7, 16, 0, 16},
 {7, 32, 0, 32},
 {7, 20, 2, 0},
 {99, 1, 2, 0},
};
#define PV_CONFIG_COUNT (sizeof pv_config / sizeof pv_config[0])
