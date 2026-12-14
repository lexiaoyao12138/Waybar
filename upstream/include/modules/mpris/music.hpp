#pragma once

#include <glib.h>

#include <algorithm>
#include <string>
#include <string_view>

namespace waybar::modules::mpris {

// MPRIS has no required media-kind field. Prefer explicit tags, then use
// conservative source hints. Browser videos can also have artists and artwork.
inline bool isMusic(std::string player, GVariant* metadata) {
  auto lower = [](std::string text) {
    std::transform(text.begin(), text.end(), text.begin(), g_ascii_tolower);
    return text;
  };
  auto field = [&](const char* key) {
    const char* value = nullptr;
    return metadata && g_variant_lookup(metadata, key, "&s", &value) ? lower(value) : "";
  };
  for (auto key : {"xesam:contentType", "xesam:mediaType", "media.role", "mediaType"}) {
    const auto kind = field(key);
    if (kind == "music" || kind == "song" || kind == "track") return true;
    if (kind.starts_with("video") || kind == "movie" || kind == "podcast" || kind == "episode" ||
        kind == "audiobook" || kind == "speech")
      return false;
  }

  const auto url = field("xesam:url");
  if (url.starts_with("spotify:")) return url.starts_with("spotify:track:");
  if (url.starts_with("https://") || url.starts_with("http://")) {
    const auto start = url.find("//") + 2;
    const auto host = url.substr(start, url.find_first_of("/?#", start) - start);
    const auto path = url.substr(0, url.find_first_of("?#"));
    if (path.find("/episode/") != std::string::npos ||
        path.find("/podcast/") != std::string::npos || path.find("/show/") != std::string::npos ||
        path.find("/music-video/") != std::string::npos)
      return false;
    for (auto site : {"music.youtube.com", "music.apple.com", "music.163.com", "y.qq.com",
                      "open.spotify.com", "music.amazon.com", "listen.tidal.com"})
      if (host == site) return true;
  }
  if (url.starts_with("file://")) {
    const auto file = url.substr(0, url.find_first_of("?#"));
    for (auto ext : {".mp3", ".flac", ".m4a", ".wav", ".ogg", ".opus", ".aac", ".ape", ".alac"})
      if (file.ends_with(ext)) return true;
    return false;
  }

  player = lower(player);
  for (auto name : {"music", "spotify", "spotifyd", "feishin", "yesplaymusic",
                    "netease-cloud-music", "qqmusic", "lx-music-desktop", "cider", "strawberry",
                    "elisa", "audacious", "rhythmbox", "lollypop", "mpd", "youtube-music"})
    if (player == name) return true;
  return false;
}

}  // namespace waybar::modules::mpris
