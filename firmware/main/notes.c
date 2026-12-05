#include "notes.h"

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "note_fsm.h"
#include "storage.h"

static const char *TAG = "notes";
static note_fsm_t s_note;
static portMUX_TYPE s_mux = portMUX_INITIALIZER_UNLOCKED;

void notes_init(uint32_t timeout_min)
{
    note_init(&s_note, timeout_min * 60000u);
}

void notes_set_timeout_min(uint32_t timeout_min)
{
    portENTER_CRITICAL(&s_mux);
    note_set_timeout_ms(&s_note, timeout_min * 60000u);
    portEXIT_CRITICAL(&s_mux);
}

uint32_t notes_current(void)
{
    portENTER_CRITICAL(&s_mux);
    uint32_t id = note_current(&s_note);
    portEXIT_CRITICAL(&s_mux);
    return id;
}

void notes_saved(uint32_t rec_id, uint32_t now_ms)
{
    portENTER_CRITICAL(&s_mux);
    note_saved(&s_note, rec_id, now_ms);
    uint32_t note = s_note.note_id;
    portEXIT_CRITICAL(&s_mux);
    ESP_LOGI(TAG, "segment rec=%lu note=%lu", (unsigned long)rec_id, (unsigned long)note);
}

void notes_activity(uint32_t now_ms)
{
    portENTER_CRITICAL(&s_mux);
    note_activity(&s_note, now_ms);
    portEXIT_CRITICAL(&s_mux);
}

static bool finish(bool had, uint32_t note, uint32_t last, const char *reason)
{
    if (!had) {
        return false;
    }
    storage_lock();
    int err = dlog_mark_note_end(storage_log(), last);
    storage_unlock();
    ESP_LOGI(TAG, "close note=%lu last=%lu (%s) err=%d", (unsigned long)note, (unsigned long)last,
             reason, err);
    return true;
}

bool notes_close(const char *reason)
{
    uint32_t last = 0;
    portENTER_CRITICAL(&s_mux);
    uint32_t note = s_note.note_id;
    bool had = note_close(&s_note, &last);
    portEXIT_CRITICAL(&s_mux);
    return finish(had, note, last, reason);
}

bool notes_request_close(bool segment_pending)
{
    uint32_t last = 0;
    portENTER_CRITICAL(&s_mux);
    uint32_t note = s_note.note_id;
    bool had = note_request_close(&s_note, segment_pending, &last);
    portEXIT_CRITICAL(&s_mux);
    if (segment_pending) {
        ESP_LOGI(TAG, "close requested, waiting for segment");
    }
    return finish(had, note, last, "click");
}

bool notes_segment_done(void)
{
    uint32_t last = 0;
    portENTER_CRITICAL(&s_mux);
    uint32_t note = s_note.note_id;
    bool had = note_segment_done(&s_note, &last);
    portEXIT_CRITICAL(&s_mux);
    return finish(had, note, last, "click after segment");
}

bool notes_close_if_expired(uint32_t now_ms)
{
    portENTER_CRITICAL(&s_mux);
    bool exp = note_expired(&s_note, now_ms);
    portEXIT_CRITICAL(&s_mux);
    return exp && notes_close("timeout");
}

bool notes_open(void)
{
    portENTER_CRITICAL(&s_mux);
    bool o = note_is_open(&s_note);
    portEXIT_CRITICAL(&s_mux);
    return o;
}

bool notes_hides(uint32_t rec_note_id)
{
    portENTER_CRITICAL(&s_mux);
    bool h = note_hides(&s_note, rec_note_id);
    portEXIT_CRITICAL(&s_mux);
    return h;
}
