#pragma once
#include <gtkmm/widget.h>
#include <json/json.h>
#include <filesystem>
#include <fstream>
#include <functional>

namespace waybar::util {
inline void snapshotLayout(Gtk::Widget& window, const std::filesystem::path& path) {
  int scale = window.get_scale_factor();
  auto surface = Cairo::ImageSurface::create(Cairo::FORMAT_ARGB32,
      window.get_allocated_width()*scale, window.get_allocated_height()*scale);
  auto cr = Cairo::Context::create(surface);
  cr->scale(scale, scale);
  gtk_widget_draw(window.gobj(), cr->cobj());
  surface->write_to_png(path.string()+".png");
  Json::Value report;
  report["scale"] = scale;
  report["width"] = window.get_allocated_width();
  auto bounds = [&](GtkWidget* widget) {
    Json::Value value;
    int x=0,y=0;
    gtk_widget_translate_coordinates(widget,window.gobj(),0,0,&x,&y);
    value["x"]=x;value["y"]=y;
    value["width"]=gtk_widget_get_allocated_width(widget);
    value["height"]=gtk_widget_get_allocated_height(widget);
    return value;
  };
  std::function<void(GtkWidget*)> walk = [&](GtkWidget* widget) {
    if (!GTK_IS_CONTAINER(widget)) return;
    auto* children=gtk_container_get_children(GTK_CONTAINER(widget));
    bool right=gtk_style_context_has_class(gtk_widget_get_style_context(widget),"modules-right");
    bool workspaces=std::string(gtk_widget_get_name(widget))=="workspaces";
    bool tasks = gtk_style_context_has_class(gtk_widget_get_style_context(widget), "niri-taskbar");
    if (tasks && !report.isMember("tasks")) report["tasks"] = Json::arrayValue;
    for(auto* node=children;node;node=node->next) {
      auto* child=GTK_WIDGET(node->data);
      if (!gtk_widget_get_visible(child)) continue;
      const std::string name = gtk_widget_get_name(child);
      if (name == "custom-clock" || name == "custom-weather" || name == "custom-weather-temperature" ||
          name == "mpris" || name == "mpris-title") report["center"][name] = bounds(child);
      if(right) report["right"].append(bounds(child));
      if(workspaces && GTK_IS_BUTTON(child)) report["workspaces"].append(bounds(child));
      if (tasks && GTK_IS_BUTTON(child)) report["tasks"].append(bounds(child));
      walk(child);
    }
    g_list_free(children);
  };
  walk(window.gobj());
  std::ofstream(path.string()+".json")<<report.toStyledString();
}
}
