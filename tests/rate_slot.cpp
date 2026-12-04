#include "util/stable_readout.hpp"
#include <gtkmm.h>
#include <iostream>
#include <cstdlib>
#include <cstdint>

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
  row.pack_start(arrow,false,false);row.pack_start(value,false,false);row.pack_start(percentage,false,false);
  value.set_text("1.00 KB/s");percentage.set_text("02%");
  win.add(row);win.show_all();
  while(Gtk::Main::events_pending())Gtk::Main::iteration(false);
  int expected=-1,index=0,unit_top=-1,unit_bottom=-1;bool passed=true;
  int scale=std::atoi(std::getenv("GDK_SCALE") ? std::getenv("GDK_SCALE") : "1");
  const char* percentages[]={"00%","01%","09%","10%","11%","50%","88%","99%","100%","02%"};
  for(const auto* text:{"0.00 B/s","9.99 B/s","10.0 B/s","999 B/s","1.00 KB/s","99.9 KB/s","999 MB/s","8.88 GB/s","999 TB/s","--.-- KB/s"}) {
    value.set_markup(std::string("<span font_features='tnum=1'>")+text+"</span>");
    percentage.set_markup(std::string("<span font_features='tnum=1'>")+percentages[index++]+"</span>");
    while(Gtk::Main::events_pending())Gtk::Main::iteration(false);
    int minimum,natural;row.get_preferred_width(minimum,natural);
    if(expected<0)expected=natural;
    passed &= expected==natural;
    GtkAllocation allocation{0,0,natural,32};gtk_widget_size_allocate(GTK_WIDGET(row.gobj()),&allocation);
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
      passed &= first==0 && last==w-1;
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
      passed &= max_blank<=6*scale;
      biggest_gap=std::max(biggest_gap,max_blank);
    }
    passed &= value.get_allocation().get_x()-(arrow.get_allocation().get_x()+arrow.get_allocated_width())==3;
    std::cout<<text<<": total width="<<natural<<", no leading/trailing blank; largest internal blank="<<biggest_gap<<" device px\n";
  }
  return passed?0:1;
}
