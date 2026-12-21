#include "util/ink_label.hpp"
#include "util/optical_pixbuf.hpp"
#include <gtkmm.h>
#include <json/json.h>
#include <iostream>
#include <fstream>
#include <memory>
#include <cmath>
#include <cstdint>

// Offscreen windows report scale 1 on Wayland even on a 2x output.
// Explicitly drive the raster scale to exercise the actual 2x rendering path.
class TestInkLabel : public waybar::util::InkLabel {
 protected:
  int rasterScale() const override { const char* v=std::getenv("GDK_SCALE"); return v ? std::max(1,std::atoi(v)) : 1; }
};
int main(int argc,char**argv) {
  Gtk::Main app(argc,argv);
  auto css=Gtk::CssProvider::create();
  css->load_from_data("* { background: transparent; color: white; border: none; padding: 0; margin: 0; min-width: 0; min-height: 0; font-family: 'SF Pro Display'; font-size: 14px; font-weight: 600; }");
  Gtk::StyleContext::add_provider_for_screen(Gdk::Screen::get_default(),css,GTK_STYLE_PROVIDER_PRIORITY_USER);
  Gtk::OffscreenWindow win;
  Gtk::Box row(Gtk::ORIENTATION_HORIZONTAL,8);
  std::vector<std::unique_ptr<TestInkLabel>> labels;
  std::vector<std::string> markups={
    "<span font_family='FontAwesome' weight='normal'></span>",
    "<span font_family='JetBrainsMono Nerd Font Propo' weight='normal'>󰈀</span>",
    "<span font_family='FontAwesome' weight='normal'></span>",
    "<span font_family='FontAwesome' weight='normal'></span>",
    "<span font_features='tnum=1'>10.3 KB/s</span>",
    "<span font_family='FontAwesome' weight='normal'></span>",
    "<span font_features='tnum=1'>999 B/s</span>",
    "<span font_family='JetBrainsMono Nerd Font Propo' weight='normal'>󰍛</span>",
    "<span font_features='tnum=1'>02%</span>",
    "<span font_family='JetBrainsMono Nerd Font Propo' weight='normal'></span>",
    "<span font_features='tnum=1'>100%</span>",
    "<span font_family='JetBrainsMono Nerd Font Propo' weight='normal'>󰋊</span>",
    "<span font_features='tnum=1'>60%</span>",
    "<span font_family='FontAwesome' weight='normal'></span>",
    "<span font_family='JetBrainsMono Nerd Font Propo' weight='normal'>󰤮</span>",
    "<span font_family='JetBrainsMono Nerd Font Propo' weight='normal'>󰋋</span>"
  };
  for (auto& markup:markups) {
    auto label=std::make_unique<TestInkLabel>();
    label->setOpticalAlign(true); label->set_markup(markup);
    row.pack_start(*label,false,false); labels.push_back(std::move(label));
  }
  // The clock must stay put when the media button switches actions.
  Json::Value config;
  std::ifstream("resources/lexiaoyao/config.json") >> config;
  auto media_css = Gtk::CssProvider::create();
  media_css->load_from_path("resources/lexiaoyao/style.css");
  for (const auto* state : {"playing", "paused"}) {
    auto label = std::make_unique<TestInkLabel>();
    label->set_name("mpris");
    label->get_style_context()->add_provider(media_css, GTK_STYLE_PROVIDER_PRIORITY_USER);
    label->get_style_context()->add_class(state);
    label->setOpticalAlign(true);
    g_object_set_data(G_OBJECT(label->gobj()), "waybar-optical-center-bounds", GINT_TO_POINTER(1));
    label->set_text(config["mpris"]["status-icons"][state].asString());
    row.pack_start(*label, false, false);
    labels.push_back(std::move(label));
  }
  const auto audio_start = labels.size();
  for (const auto* icon : {"", "", "", ""}) {
    auto label = std::make_unique<TestInkLabel>();
    label->set_name("custom-audio");
    label->get_style_context()->add_provider(media_css, GTK_STYLE_PROVIDER_PRIORITY_USER);
    label->setOpticalAlign(true);
    label->set_text(icon);
    row.pack_start(*label, false, false);
    labels.push_back(std::move(label));
  }
  win.add(row); win.set_default_size(-1,32);win.show_all();
  while (Gtk::Main::events_pending()) Gtk::Main::iteration(false);
  int scale=std::getenv("GDK_SCALE") ? std::max(1,std::atoi(std::getenv("GDK_SCALE"))) : 1;
  int previous_right=-8*scale;
  bool passed = labels[markups.size()]->get_allocated_width() == labels[audio_start - 1]->get_allocated_width();
  if (!passed) std::cerr << "MPRIS button width changed between playing and paused\n";
  auto strip=Cairo::ImageSurface::create(Cairo::FORMAT_ARGB32,row.get_allocated_width()*scale,32*scale);
  auto strip_cr=Cairo::Context::create(strip);strip_cr->scale(scale,scale);gtk_widget_draw(GTK_WIDGET(row.gobj()),strip_cr->cobj());
  strip->write_to_png("artifacts/optical-"+std::to_string(scale)+"x.png");
  double previous_audio_alpha = 0;
  std::vector<uint32_t> speaker;
  for (size_t i=0;i<labels.size();++i) {
    auto& label=*labels[i];int w=label.get_allocated_width(),h=label.get_allocated_height();
    auto surface=Cairo::ImageSurface::create(Cairo::FORMAT_ARGB32,w*scale,h*scale);
    auto cr=Cairo::Context::create(surface);cr->scale(scale,scale);gtk_widget_draw(GTK_WIDGET(label.gobj()),cr->cobj());surface->flush();
    int left=w*scale,right=-1;double sum=0,moment=0;
    for(int y=0;y<h*scale;++y){auto* pixels=reinterpret_cast<uint32_t*>(surface->get_data()+y*surface->get_stride());
      for(int x=0;x<w*scale;++x){unsigned a=pixels[x]>>24;if(a<=8)continue;
        left=std::min(left,x);right=std::max(right,x);sum+=a;moment+=a*(y+0.5);}}
    if (i >= audio_start) {
      passed &= w == labels[audio_start]->get_allocated_width() && sum > previous_audio_alpha;
      previous_audio_alpha = sum;
      std::vector<uint32_t> current;
      for (int y = 0; y < h * scale; ++y) {
        const auto* pixels = reinterpret_cast<const uint32_t*>(
            surface->get_data() + y * surface->get_stride());
        current.insert(current.end(), pixels, pixels + w * scale / 2);
      }
      if (i == audio_start) speaker = current;
      passed &= current == speaker;
    }
    int origin=label.get_allocation().get_x()*scale;
    int gap=origin+left-previous_right;
    double error=sum ? std::abs(moment/sum-h*scale/2.0) : 999;
    bool ok=sum && left==0 && right==w*scale-1 && error<=0.6 && (i==0 || gap==8*scale);
    std::cout<<i<<" width="<<w<<" ink="<<left<<":"<<right<<" centroid_error="<<error<<" gap="<<gap<<" "<<(ok?"PASS":"FAIL")<<"\n";
    passed &= ok;previous_right=origin+right+1;
  }
  // Asymmetric raster with transparent bearings must crop and optically recenter.
  auto pix=Gdk::Pixbuf::create(Gdk::COLORSPACE_RGB,true,8,20*scale,14*scale);pix->fill(0);
  for(int y=2*scale;y<10*scale;++y)for(int x=3*scale;x<12*scale;++x){auto*q=pix->get_pixels()+y*pix->get_rowstride()+4*x;q[0]=q[1]=q[2]=q[3]=255;}
  auto cropped=waybar::util::opticalPixbuf(pix,scale);
  passed &= cropped->get_width()==9*scale;
  return passed?0:1;
}
