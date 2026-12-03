#pragma once
#include "world/Tempo.h"
#include "GamePrefs.h"
#include <imgui.h>

namespace ember {
struct TempoPanel {
  std::array<std::array<float,73>,tempo::Count> forecast{};
  tempo::Config forecastConfig{};
  std::int64_t forecastMinute=INT64_MIN;
  bool draw(tempo::Config& config, tempo::Timeline& timeline, std::int64_t milliseconds) {
    ImGui::SetNextItemOpen(true,ImGuiCond_Once);
    const std::string treeTitle = uiEnglish() ? "Global weather" : "Tempo global";
    if(!ImGui::TreeNode(treeTitle.c_str())) return false;
    bool changed=ImGui::Checkbox(uiEnglish() ? "Seeded weather" : "Tempo por semente",&config.enabled);
    changed|=ImGui::InputScalar(uiEnglish() ? "Seed" : "Semente",ImGuiDataType_U32,&config.seed);
    float chaos=config.chaos/1000.0f;
    if(ImGui::SliderFloat(uiEnglish() ? "Chaos" : "Caos",&chaos,0,1,"%.3f")) { config.chaos=static_cast<int>(chaos*1000+0.5f); changed=true; }
    const char* states=uiEnglish()
        ? "Natural\0Clear\0Overcast\0Warm front\0Cold front\0Storm\0Fog\0"
        : "Natural\0Limpo\0Nublado\0Frente quente\0Frente fria\0Tempestade\0Neblina\0";
    changed|=ImGui::Combo(uiEnglish() ? "Force state (test)" : "Forcar estado (teste)",&config.forced,states);
    if(changed) timeline.configure(config,milliseconds);
    auto current=timeline.at(milliseconds);
    ImGui::Text(uiEnglish() ? "State: %s" : "Estado: %s",tempo::label(current.state));
    ImGui::TextUnformatted(config.enabled?(uiEnglish()?"Active; control transition: 10 game minutes":"Ativo; transicao de controles: 10 minutos de jogo"):(uiEnglish()?"Off; existing visual values preserved":"Desligado; valores visuais existentes preservados"));
    if(ImGui::TreeNode(uiEnglish() ? "Numbers & forecast: next 72 hours" : "Numeros e previsao: proximas 72 horas")) {
      auto m=tempo::floorDiv(milliseconds,60000);
      if(forecastMinute!=m || !(forecastConfig==config)) {
        for(int hour=0;hour<=72;++hour) {
          const auto s=tempo::minute(m+hour*60,config);
          for(int f=0;f<tempo::Count;++f) forecast[f][hour]=static_cast<float>(s.value(f));
        }
        forecastMinute=m; forecastConfig=config;
      }
      for(int f=0;f<tempo::Count;++f) {
        ImGui::Text("%s: %.4f",tempo::names[f],current.value(f));
        ImGui::PushID(f);
        ImGui::PlotLines("##72h",forecast[f].data(),73,0,uiEnglish()?"0 to 72 hours (1 h/sample)":"0 a 72 horas (1 h/amostra)",FLT_MAX,FLT_MAX,{0,46});
        ImGui::PopID();
      }
      ImGui::TreePop();
    }
    ImGui::TreePop(); return changed;
  }
};
} // namespace ember
