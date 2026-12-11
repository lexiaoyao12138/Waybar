#include "util/stable_readout.hpp"
#include <gtkmm.h>
#include <iostream>
#include <cstdlib>
#include <cstdint>
#include <vector>
#include <algorithm>

// Compare each painted column with Pango's original raster. Any horizontal
// scaling changes this signature, even when the visible bounds still match.
static std::vector<uint64_t> columns(const Cairo::RefPtr<Cairo::ImageSurface>& surface) {
  surface->flush();
  std::vector<uint64_t> sums(surface->get_width());
  int first=surface->get_width(),last=-1;
  for(int x=0;x<surface->get_width();++x)for(int y=0;y<surface->get_height();++y) {
    auto* pixels=reinterpret_cast<const uint32_t*>(surface->get_data()+y*surface->get_stride());
    unsigned alpha=pixels[x]>>24;
    sums[x]+=alpha;
    if(alpha>8){first=std::min(first,x);last=std::max(last,x);}
  }
  return last<first ? std::vector<uint64_t>{} : std::vector<uint64_t>(sums.begin()+first,sums.begin()+last+1);
}

static std::vector<uint64_t> paintedColumns(std::vector<uint64_t> values) {
  values.erase(std::remove(values.begin(), values.end(), 0), values.end());
  return values;
}

static std::vector<uint64_t> originalColumns(Gtk::Label& label,int scale) {
  auto* layout=pango_layout_copy(label.get_layout()->gobj());
  pango_layout_set_width(layout,-1);
  PangoRectangle ink;pango_layout_get_pixel_extents(layout,&ink,nullptr);
  auto surface=Cairo::ImageSurface::create(Cairo::FORMAT_ARGB32,(ink.width+8)*scale,(ink.height+8)*scale);
  auto cr=Cairo::Context::create(surface);cr->scale(scale,scale);
  gtk_render_layout(label.get_style_context()->gobj(),cr->cobj(),4-ink.x,4-ink.y,layout);
  g_object_unref(layout);
  return columns(surface);
}

class Readout : public waybar::util::StableReadout {
 protected:
  int rasterScale() const override { return std::atoi(std::getenv("GDK_SCALE") ? std::getenv("GDK_SCALE") : "1"); }
};
int main(int argc,char** argv) {
  Gtk::Main app(argc,argv);
  auto css=Gtk::CssProvider::create();
  css->load_from_data("* {padding:0; margin:0; border:none; min-width:0; min-height:0; color:white; font-family:'SF Pro Display'; font-size:14px; font-weight:600;}");
  Gtk::StyleContext::add_provider_for_screen(Gdk::Screen::get_default(),css,GTK_STYLE_PROVIDER_PRIORITY_USER);
  Gtk::OffscreenWindow win;
  Gtk::Box row(Gtk::ORIENTATION_HORIZONTAL,3);
  waybar::util::InkLabel arrow;arrow.setOpticalAlign(true);arrow.set_text("↑");
  Readout value,percentage;
  value.setReference("88.8 KB/s");percentage.setReference("88%");
  value.setFixedReadout({"88.8 KB/s", "88.8 MB/s", "88.8 GB/s", "88.8 TB/s"}, " ");
  percentage.setFixedReadout({"88%", "N/A"}, "%");
  row.pack_start(arrow,false,false);row.pack_start(value,false,false);row.pack_start(percentage,false,false);
  value.set_text("1.00 KB/s");percentage.set_text("02%");
  win.add(row);win.show_all();
  while(Gtk::Main::events_pending())Gtk::Main::iteration(false);
  int index=0,unit_top=-1,unit_bottom=-1,fixed_width=-1,percentage_width=-1;bool passed=true;
  int scale=std::atoi(std::getenv("GDK_SCALE") ? std::getenv("GDK_SCALE") : "1");
  const char* percentages[]={"00%","01%","09%","10%","11%","50%","88%","99%","99%","02%"};
  for(const auto* text:{"0.01 KB/s","0.02 KB/s","0.10 KB/s","0.99 KB/s","1.00 KB/s","99.9 KB/s","0.10 MB/s","8.88 GB/s","99.9 TB/s","-.-- KB/s"}) {
    value.set_markup(std::string("<span font_features='tnum=1'>")+text+"</span>");
    percentage.set_markup(std::string("<span font_features='tnum=1'>")+percentages[index++]+"</span>");
    while(Gtk::Main::events_pending())Gtk::Main::iteration(false);
    int minimum,natural;row.get_preferred_width(minimum,natural);
    GtkAllocation allocation{0,0,natural,32};gtk_widget_size_allocate(GTK_WIDGET(row.gobj()),&allocation);
    if(fixed_width<0)fixed_width=value.get_allocated_width();
    passed &= value.get_allocated_width()==fixed_width;
    if(percentage_width<0)percentage_width=percentage.get_allocated_width();
    passed &= percentage.get_allocated_width()==percentage_width;
    int biggest_gap=0;
    for(auto* label:{&value,&percentage}) {
      int w=label->get_allocated_width()*scale,h=label->get_allocated_height()*scale;
      auto surface=Cairo::ImageSurface::create(Cairo::FORMAT_ARGB32,w,h);
      auto cr=Cairo::Context::create(surface);cr->scale(scale,scale);
      gtk_widget_draw(GTK_WIDGET(label->gobj()),cr->cobj());surface->flush();
      int first=w,last=-1,blank=0,max_blank=0;
      for(int x=0;x<w;++x) {
        bool painted=false;
        for(int y=0;y<h;++y){auto* p=reinterpret_cast<uint32_t*>(surface->get_data()+y*surface->get_stride());painted|=(p[x]>>24)>8;}
        if(painted){first=std::min(first,x);last=x;max_blank=std::max(max_blank,blank);blank=0;}
        else if(first<w)++blank;
      }
      passed &= first==0 && last>=w-scale;
      if(label==&value)passed &= last==w-1;
      std::cout<<" edges="<<first<<":"<<last<<"/"<<w<<"; ";
      auto original=originalColumns(*label,scale);
      bool unscaled=paintedColumns(columns(surface))==paintedColumns(original);
      // A wider allocation must also leave glyphs at their natural width.
      auto allocation=label->get_allocation();
      auto wider=allocation;wider.set_width(allocation.get_width()+11);
      label->size_allocate(wider);
      auto extra=Cairo::ImageSurface::create(Cairo::FORMAT_ARGB32,w+11*scale,h);
      auto extra_cr=Cairo::Context::create(extra);extra_cr->scale(scale,scale);
      gtk_widget_draw(GTK_WIDGET(label->gobj()),extra_cr->cobj());
      unscaled &= paintedColumns(columns(extra))==paintedColumns(original);
      label->size_allocate(allocation);
      passed &= unscaled;
      std::cout<<" original glyph columns="<<(unscaled?"PASS":"FAIL")<<"; ";
      if(label==&value) {
        int top=h,bottom=-1;
        // The trailing B/s, including the slash, stays on the same font baseline
        // even when the leading digits have a different optical center.
        for(int y=0;y<h;++y) {
          auto* pixels=reinterpret_cast<uint32_t*>(surface->get_data()+y*surface->get_stride());
          for(int x=std::max(0,w-24*scale);x<w;++x)if((pixels[x]>>24)>8){top=std::min(top,y);bottom=std::max(bottom,y);}
        }
        if(unit_top<0){unit_top=top;unit_bottom=bottom;}
        passed &= top==unit_top && bottom==unit_bottom;
        std::cout<<" unit vertical bounds="<<top<<":"<<bottom<<"; ";
      }
      // The offline placeholder is narrower than digits; its spare width stays
      // inside the readout rather than changing either neighboring icon gap.
      passed &= max_blank<=(label==&value ? 18 : 8)*scale;
      biggest_gap=std::max(biggest_gap,max_blank);
    }
    passed &= value.get_allocation().get_x()-(arrow.get_allocation().get_x()+arrow.get_allocated_width())==3;
    std::cout<<text<<": natural total width="<<natural<<"; largest internal blank="<<biggest_gap<<" device px\n";
  }
  // Every percentage and the unavailable state retain the same layout width.
  for(int number=0;number<=100;++number) {
    std::string text=number==100 ? "N/A" : (number<10 ? "0" : "")+std::to_string(number)+"%";
    percentage.set_text(text);
    int minimum,natural;percentage.get_preferred_width(minimum,natural);
    passed &= minimum==percentage_width && natural==percentage_width;
  }
  // Both a plain time and date/time retain their width and external ink gaps.
  Readout clock;
  clock.setFixedReadout();
  row.pack_start(clock,false,false);clock.show();
  for(const auto& times:std::vector<std::vector<std::string>>{
      {"01:11","08:08","12:59","23:00"},
      {"2026-12-11 01:11","2026-12-11 08:08","2026-12-11 12:59","2026-12-31 23:00"},
      {"星期五 01:11:11","星期五 08:08:08","星期五 12:59:59","星期五 23:00:00"}}) {
    int clock_width=-1;
    for(const auto& time:times) {
      clock.set_markup("<span font_features='tnum=1'>"+time+"</span>");
      while(Gtk::Main::events_pending())Gtk::Main::iteration(false);
      int minimum,natural;clock.get_preferred_width(minimum,natural);
      if(clock_width<0)clock_width=natural;
      passed &= natural==clock_width;
      Gtk::Allocation allocation;allocation.set_width(natural);allocation.set_height(32);
      clock.size_allocate(allocation);
      auto surface=Cairo::ImageSurface::create(Cairo::FORMAT_ARGB32,natural*scale,32*scale);
      auto cr=Cairo::Context::create(surface);cr->scale(scale,scale);
      gtk_widget_draw(GTK_WIDGET(clock.gobj()),cr->cobj());
      auto rendered=columns(surface);
      const bool edges=rendered.size()==static_cast<size_t>(natural*scale);
      const bool glyphs=paintedColumns(rendered)==paintedColumns(originalColumns(clock,scale));
      passed &= edges && glyphs;
      std::cout<<time<<": fixed clock width="<<natural<<" edges="<<edges<<" glyphs="<<glyphs<<"\n";
    }
  }
  std::cout<<(passed?"PASS":"FAIL")<<": fixed widths, painted edges, natural glyphs, stable baselines\n";
  return passed?0:1;
}
