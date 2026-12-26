#pragma once

// The 60 second channel survey.

#include "../drawing.h"
#include "../state.h"

namespace {

void build_survey(lv_obj_t * parent)
{
#if defined(LILYSHARK_DEVICE)
    {
    add_status_bar(parent, "SURVEY");
    const std::uint32_t elapsed_ms = survey_running
        ? survey_elapsed_ms : (survey_has_result ? 60000U : 0U);
    const std::uint32_t bounded_ms = elapsed_ms > 60000U ? 60000U : elapsed_ms;
    const SurveySnapshot &survey = survey_accumulator.snapshot();

    put_label(parent, survey_running ? "CAPTURING" : (survey_has_result ? "COMPLETE" : "READY"),
              10, 40,
              survey_running ? theme::amber() : theme::lime(), &font_pixel_18x24);
    char line[64]{};
    std::snprintf(line, sizeof(line), "%luS/60S", static_cast<unsigned long>(bounded_ms / 1000U));
    put_label(parent, line, 248, 88, theme::lime(), &font_pixel_6x8);

    lv_obj_t *progress = theme::rect(parent, 9, 84, 221, 23, theme::background());
    lv_obj_set_style_border_width(progress, 1, 0);
    lv_obj_set_style_border_color(progress, theme::text_muted(), 0);
    const lv_coord_t fill = static_cast<lv_coord_t>((bounded_ms * 215ULL) / 60000ULL);
    if(fill > 0) theme::rect(progress, 3, 3, fill, 17, theme::lime());

    put_label(parent, "FRAMES", 10, 118, theme::pink(), &font_pixel_6x8);
    std::snprintf(line, sizeof(line), "%llu",
                  static_cast<unsigned long long>(survey.total_frames));
    put_label(parent, line, 10, 130, theme::text(), &font_pixel_18x24);
    put_label(parent, "SOURCES", 110, 118, theme::pink(), &font_pixel_6x8);
    std::snprintf(line, sizeof(line), "%u%s",
                  static_cast<unsigned>(survey.unique_sources),
                  survey.unique_sources_overflowed ? "+" : "");
    put_label(parent, line, 110, 130, theme::text(), &font_pixel_18x24);
    put_label(parent, "SNR", 220, 118, theme::pink(), &font_pixel_6x8);
    if (!survey.has_best_snr) std::snprintf(line, sizeof(line), "--");
    else std::snprintf(line, sizeof(line), "%+.1f",
                       static_cast<double>(survey.best_snr_db_x10) / 10.0);
    put_label(parent, line, 220, 130, theme::cyan(), &font_pixel_18x24);
    put_label(parent, "CRC", 10, 164, theme::pink(), &font_pixel_6x8);
    std::snprintf(line, sizeof(line), "%llu",
                  static_cast<unsigned long long>(survey.crc_invalid_frames));
    put_label(parent, line, 46, 164,
              survey.crc_invalid_frames == 0 ? theme::cyan() : theme::fault(),
              &font_pixel_6x8);
    draw_survey_result_actions(parent, survey_has_result && !survey_running);
    const bool spectrum_active = radio_service.spectrumStatus().active();
    const bool receive_paused = survey_running && !radio_service.status().receiving;
    const char *footer = spectrum_active ? "SPECTRUM SCANNING" :
        (receive_paused ? "RX PAUSED" :
         (survey_running ? "CAPTURING" :
          (survey_has_result ? "COMPLETE" : "READY")));
    draw_start_stop_strip(parent, footer,
                          spectrum_active || survey_running ? theme::amber() : theme::pink(),
                          survey_running ? "STOP" : "START",
                          !spectrum_active, survey_running);
    return;
    }
#else
    add_simulator_live_status_bar(parent, "SURVEY");
    const simulator::SurveySnapshot &survey = simulator_live_telemetry.survey();
    const char *state = survey.running ? "CAPTURING" : (survey.complete ? "COMPLETE" : "READY");
    put_label(parent, state, 10, 40,
              survey.running ? theme::amber() : theme::lime(),
              &font_pixel_18x24);
    char value[40]{};
    std::snprintf(value, sizeof(value), "%luS/60S",
                  static_cast<unsigned long>(survey.elapsed_ms / 1000U));
    put_label(parent, value, 248, 88, theme::lime(), &font_pixel_6x8);

    lv_obj_t * progress = theme::rect(parent, 9, 84, 221, 23, theme::background());
    lv_obj_set_style_border_width(progress, 1, 0);
    lv_obj_set_style_border_color(progress, theme::text_muted(), 0);
    const lv_coord_t fill = static_cast<lv_coord_t>(
        (static_cast<std::uint64_t>(survey.elapsed_ms) * 215ULL) / 60000ULL);
    if(fill > 0) theme::rect(progress, 3, 3, fill, 17, theme::lime());

    put_label(parent, "FRAMES", 10, 118, theme::pink(), &font_pixel_6x8);
    std::snprintf(value, sizeof(value), "%lu", static_cast<unsigned long>(survey.frames));
    put_label(parent, value, 10, 130, theme::text(), &font_pixel_18x24);
    put_label(parent, "SOURCES", 110, 118, theme::pink(), &font_pixel_6x8);
    std::snprintf(value, sizeof(value), "%u", static_cast<unsigned>(survey.nodes_heard));
    put_label(parent, value, 110, 130, theme::text(), &font_pixel_18x24);
    put_label(parent, "SNR", 220, 118, theme::pink(), &font_pixel_6x8);
    if (survey.frames == 0U) std::snprintf(value, sizeof(value), "--");
    else std::snprintf(value, sizeof(value), "%+.1f",
                       static_cast<double>(survey.best_snr_db_x10) / 10.0);
    put_label(parent, value, 220, 130, theme::cyan(), &font_pixel_18x24);
    put_label(parent, "CRC", 10, 164, theme::pink(), &font_pixel_6x8);
    std::snprintf(value, sizeof(value), "%lu",
                  static_cast<unsigned long>(survey.crc_invalid_frames));
    put_label(parent, value, 46, 164,
              survey.crc_invalid_frames == 0U ? theme::cyan() : theme::fault(),
              &font_pixel_6x8);
    draw_survey_result_actions(parent, survey.complete && !survey.running);
    const char *footer = simulator_spectrum_scanning ? "SPECTRUM SCANNING" :
        (survey.running ? "CAPTURING" :
         (survey.complete ? "COMPLETE" : "READY"));
    draw_start_stop_strip(parent, footer,
                          simulator_spectrum_scanning || survey.running ? theme::amber()
                                                                        : theme::pink(),
                          survey.running ? "STOP" : "START",
                          !simulator_spectrum_scanning, survey.running);
#endif
}

} // namespace
