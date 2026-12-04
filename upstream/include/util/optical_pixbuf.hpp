#pragma once
#include <gdkmm/pixbuf.h>
#include <algorithm>
#include <cmath>

namespace waybar::util {
// Remove transparent side bearings and give raster icons an optical center too.
inline Glib::RefPtr<Gdk::Pixbuf> opticalPixbuf(const Glib::RefPtr<Gdk::Pixbuf>& source, int scale) {
  if (!source || !source->get_has_alpha()) return source;
  int w=source->get_width(), h=source->get_height(), channels=source->get_n_channels();
  int left=w, right=-1;
  double sum=0, moment=0;
  for (int y=0;y<h;++y) {
    const auto* row=source->get_pixels()+y*source->get_rowstride();
    for (int x=0;x<w;++x) {
      unsigned alpha=row[x*channels+channels-1];
      if (alpha<=8) continue;
      left=std::min(left,x);right=std::max(right,x);
      sum+=alpha;moment+=alpha*(y+0.5);
    }
  }
  if (!sum) return source;
  scale=std::max(1,scale);
  // Keep surface dimensions divisible by output scale; at most one device pixel
  // of horizontal quantization at either edge is unavoidable at fractional ink bounds.
  int width=((right-left+1+scale-1)/scale)*scale;
  double center=moment/sum;
  int height=static_cast<int>(std::ceil(2*std::max(center,h-center)/scale))*scale;
  int offset=static_cast<int>(std::round(height/2.0-center));
  auto result=Gdk::Pixbuf::create(Gdk::COLORSPACE_RGB,true,8,width,height);
  result->fill(0);
  auto crop=Gdk::Pixbuf::create_subpixbuf(source,left,0,right-left+1,h);
  if (crop->get_width()!=width) crop=crop->scale_simple(width,h,Gdk::INTERP_BILINEAR);
  crop->copy_area(0,0,width,h,result,0,std::max(0,offset));
  return result;
}
}
