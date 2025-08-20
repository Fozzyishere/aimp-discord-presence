//  Copyright (c) 2024 Exle
//
//  Permission is hereby granted, free of charge, to any person obtaining a
//  copy of this software and associated documentation files (the "Software"),
//  to deal in the Software without restriction, including without limitation
//  the rights to use, copy, modify, merge, publish, distribute, sublicense,
//  and/or sell copies of the Software, and to permit persons to whom the
//  Software is furnished to do so, subject to the following conditions:
//
//  The above copyright notice and this permission notice shall be included in
//  all copies or substantial portions of the Software.
//
//  THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS
//  OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
//  FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
//  AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
//  LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING
//  FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER
//  DEALINGS IN THE SOFTWARE.

#include "aimp_discord_presence.h"

#include <string>
#include <chrono>
#include <thread>
#include <atomic>

#include "aimp_core.h"
#include "aimp_filemanager.h"
#include "aimp_messages.h"
#include "aimp_player.h"
#include "utils.h"
#include "validation_utils.h"
#include "safe_string_utils.h"

__declspec(dllexport) HRESULT WINAPI AIMPPluginGetHeader(void** Header) {
  *Header = new AimpDiscordPresence();
  return S_OK;
}

LPWSTR AimpDiscordPresence::GetInfo(int index) {
  switch (index) {
    case Info::kName:
      return const_cast<LPWSTR>(L"Discord Presence");
    case Info::kAuthor:
      return const_cast<LPWSTR>(L"Exle");
    case Info::Description::kShort:
      return const_cast<LPWSTR>(L"Update your discord status with the rich presence");
  }

  return nullptr;
}

DWORD AimpDiscordPresence::GetCategory() {
  return Category::kAddons;
}

bool AimpDiscordPresence::Load() {
  if (!Aimp::Player::Service::Player()) {
    return false;
  }

  LoadConfig();
  if (!ValidateConfiguration()) {
    LogError({ErrorInfo::Category::Configuration, "Invalid configuration detected", std::chrono::system_clock::now()});
  }
  
  InitializeMessageDispatcher();

  auto result = InitializeDiscord();
  if (result != OperationResult::Success) {
    LogError({ErrorInfo::Category::Discord, "Initial Discord connection failed - will retry on track changes", std::chrono::system_clock::now()});
  }

  return true;
}

void AimpDiscordPresence::LoadConfig() {
  Aimp::Core::Service::Config config;

  LoadConfigValue(config, L"DiscordPresence\\ApplicationID", &settings.application_id);
  LoadConfigValue(config, L"DiscordPresence\\Timestamp", &settings.timestamp);
  LoadConfigValue(config, L"DiscordPresence\\UseAlbumArt", &settings.use_albumart);
  LoadConfigValue(config, L"DiscordPresence\\State.UsePlay", &settings.status.use_play);
  LoadConfigValue(config, L"DiscordPresence\\State.PlayImage", &settings.status.play_image);
  LoadConfigValue(config, L"DiscordPresence\\State.UsePause", &settings.status.use_pause);
  LoadConfigValue(config, L"DiscordPresence\\State.PauseImage", &settings.status.pause_image);
  LoadConfigValue(config, L"DiscordPresence\\State.UseRadio", &settings.status.use_radio);
  LoadConfigValue(config, L"DiscordPresence\\State.RadioImage", &settings.status.radio_image);
}

void AimpDiscordPresence::InitializeMessageDispatcher() {
  Aimp::Messages::Service::MessageDispatcher message_dispatcher;

  message_dispatcher.Hook(Aimp::Messages::Events::kPlayerState,
                          [&](DWORD message, int param1, void*, HRESULT*) {
                            OnPlayerState(message, param1);
                          });

  message_dispatcher.Hook(Aimp::Messages::Events::Stream::Start::kSubtrack,
                          [&](DWORD, int, void*, HRESULT*) {
                            OnStreamStartSubtrack();
                          });

  message_dispatcher.Hook(Aimp::Messages::Events::kPropertyValue,
                          [&](DWORD message, int param1, void*, HRESULT*) {
                            OnPropertyValue(message, param1);
                          });
}

AimpDiscordPresence::OperationResult AimpDiscordPresence::InitializeDiscord() {
  if (is_initialized_) {
    return OperationResult::Success;
  }
  
  if (settings.application_id <= 0) {
    return OperationResult::InvalidData;
  }
  
  memset(&discord_presence_, 0, sizeof(discord_presence_));
  
  Discord_Initialize(std::to_string(settings.application_id).c_str(), nullptr, 0, nullptr);
  
  is_initialized_ = true;
  consecutive_failures_ = 0;
  
  return OperationResult::Success;
}

bool AimpDiscordPresence::ValidateConfiguration() {
  bool all_valid = true;
  
  if (!ValidationUtils::IsValidApplicationId(settings.application_id)) {
    settings.application_id = 429559336982020107LL;
    all_valid = false;
  }
  
  if (!settings.status.radio_image.empty()) {
    std::string radio_url = SafeStringUtils::ToStringSafe(settings.status.radio_image);
    if (!ValidationUtils::IsValidUrl(radio_url)) {
      settings.status.radio_image = L"https://raw.githubusercontent.com/Exle/aimp-discord-presence/main/.github/aimp_icons/animated/aimp_radio.gif";
      all_valid = false;
    }
  }
  
  return all_valid;
}

void AimpDiscordPresence::LogError(const ErrorInfo& error) {
  consecutive_failures_++;
}

bool AimpDiscordPresence::ShouldRetry(const ErrorInfo& error, int max_retries) {
  return error.retry_count < max_retries;
}

template<typename T>
void AimpDiscordPresence::LoadConfigValue(Aimp::Core::Service::Config config, const std::wstring& key, T value) {
  if (!config.Get(key, value)) {
    config.Set(key, *value);
  }
}

bool AimpDiscordPresence::Unload() {
  Aimp::Messages::Service::MessageDispatcher().UnhookAll();

  std::lock_guard<std::mutex> lock(state_mutex_);
  if (is_initialized_) {
    Discord_ClearPresence();
    Discord_Shutdown();
    is_initialized_ = false;
  }
  
  current_state_.Clear();

  return true;
}

void AimpDiscordPresence::Notification(int, IUnknown*) {}
void AimpDiscordPresence::ShowSettings(HWND) {}

void AimpDiscordPresence::OnPlayerState(DWORD, int param1) {
  if (param1 == 0 || param1 == 1 && !settings.status.use_pause) {
    std::lock_guard<std::mutex> lock(state_mutex_);
    if (is_initialized_) {
      Discord_ClearPresence();
    }
    current_state_.Clear();
    return;
  }

  std::lock_guard<std::mutex> lock(state_mutex_);
  if (!is_initialized_) {
    auto result = InitializeDiscord();
    if (result != OperationResult::Success) {
      return;
    }
  }

  if (param1 == 1) {
    discord_presence_.startTimestamp = 0;
    discord_presence_.endTimestamp = 0;
  } else {
    SetTimestamp();
  }

  SetInfo();
  SetSmallImage(param1);
  UpdateDiscordPresence();
}

void AimpDiscordPresence::OnStreamStartSubtrack() {
  std::lock_guard<std::mutex> lock(state_mutex_);
  if (!is_initialized_) {
    auto result = InitializeDiscord();
    if (result != OperationResult::Success) {
      return;
    }
  }

  SetInfo();
  SetSmallImage();
  SetTimestamp();

  UpdateDiscordPresence();
}

void AimpDiscordPresence::OnPropertyValue(DWORD, int param1) {
  if (param1 == Aimp::Messages::Properties::Player::kPosition) {
    std::lock_guard<std::mutex> lock(state_mutex_);
    if (is_initialized_) {
      Aimp::Player::Service::Player player;
      if (player && player.State() == 2) {
        SetTimestamp();
        UpdateDiscordPresence();
      }
    }
  }

  Discord_RunCallbacks();
}

AimpDiscordPresence::OperationResult AimpDiscordPresence::SetInfo() {
  current_state_.Clear();

  discord_presence_.state = nullptr;
  discord_presence_.details = nullptr;
  discord_presence_.largeImageKey = "aimp";
  discord_presence_.largeImageText = nullptr;

  Aimp::Player::Service::Player player;
  if (!player) {
    return OperationResult::InternalError;
  }
  
  Aimp::FileManager::FileInfo fileinfo = player.GetInfo();

  std::wstring wtitle = fileinfo.Get<std::wstring>(Aimp::FileManager::FileInfo::Props::kTitle);
  std::wstring wartist = fileinfo.Get<std::wstring>(Aimp::FileManager::FileInfo::Props::kArtist);
  std::wstring walbum = fileinfo.Get<std::wstring>(Aimp::FileManager::FileInfo::Props::kAlbum);

  if (!wtitle.empty()) {
    std::string raw_title = SafeStringUtils::ToStringSafe(Utils::Crop(wtitle, 128));
    current_state_.title = ValidationUtils::SanitizeString(Utils::Resize(raw_title));
    current_state_.title = SafeStringUtils::EnsureUtf8(current_state_.title);
    if (!current_state_.title.empty()) {
      discord_presence_.state = current_state_.title.c_str();
    }
  }
  if (!wartist.empty()) {
    std::string raw_artist = SafeStringUtils::ToStringSafe(Utils::Crop(wartist, 128));
    current_state_.artist = ValidationUtils::SanitizeString(Utils::Resize(raw_artist));
    current_state_.artist = SafeStringUtils::EnsureUtf8(current_state_.artist);
    if (!current_state_.artist.empty()) {
      discord_presence_.details = current_state_.artist.c_str();
    }
  }
  if (!walbum.empty()) {
    std::string raw_album = SafeStringUtils::ToStringSafe(Utils::Crop(walbum, 128));
    current_state_.album = ValidationUtils::SanitizeString(Utils::Resize(raw_album));
    current_state_.album = SafeStringUtils::EnsureUtf8(current_state_.album);
    if (!current_state_.album.empty()) {
      discord_presence_.largeImageText = current_state_.album.c_str();
    }

    if (!wartist.empty() && settings.use_albumart) {
      std::string album_art_url = "https://a-n.vercel.app/" + Utils::UriEncode(current_state_.artist) +
                                                    "/" + Utils::UriEncode(current_state_.album);
      album_art_url = Utils::Crop(album_art_url, 256);
      
      if (ValidationUtils::IsValidImageUrl(album_art_url)) {
        current_state_.album_art = album_art_url;
        discord_presence_.largeImageKey = current_state_.album_art.c_str();
      }
    }
  }
  
  current_state_.is_valid = !current_state_.title.empty() || !current_state_.artist.empty();
  return OperationResult::Success;
}

AimpDiscordPresence::OperationResult AimpDiscordPresence::SetSmallImage(int state) {
  current_state_.small_image.clear();
  current_state_.small_image_text.clear();
  discord_presence_.smallImageText = nullptr;
  discord_presence_.smallImageKey = nullptr;

  Aimp::Player::Service::Player player;
  if (!player) {
    return OperationResult::InternalError;
  }
  
  Aimp::FileManager::FileInfo fileinfo = player.GetInfo();

  if (state == -1) {
    state = player.State();
  }

  std::wstring url = fileinfo.Get<std::wstring>(Aimp::FileManager::FileInfo::Props::kFileName);
  bool is_url = (url.compare(0, 7, L"http://") == 0 || url.compare(0, 8, L"https://") == 0);

  if (state == 1) {
    if (settings.status.use_pause && !settings.status.pause_image.empty()) {
      current_state_.small_image = SafeStringUtils::ToStringSafe(settings.status.pause_image);
    }
  } else if (state == 2) {
    if (is_url && settings.status.use_radio && !settings.status.radio_image.empty()) {
      current_state_.small_image = SafeStringUtils::ToStringSafe(settings.status.radio_image);
      current_state_.small_image_text = "Listening to URL";
      discord_presence_.smallImageText = current_state_.small_image_text.c_str();
    } else if (settings.status.use_play && !settings.status.play_image.empty()) {
      current_state_.small_image = SafeStringUtils::ToStringSafe(settings.status.play_image);
    }
  }

  if (!current_state_.small_image.empty()) {
    discord_presence_.smallImageKey = current_state_.small_image.c_str();
  }
  
  return OperationResult::Success;
}

AimpDiscordPresence::OperationResult AimpDiscordPresence::SetTimestamp() {
  discord_presence_.startTimestamp = 0;
  discord_presence_.endTimestamp = 0;

  Aimp::Player::Service::Player player;
  if (!player) {
    return OperationResult::InternalError;
  }
  
  double raw_position = player.Position();
  double raw_duration = player.Duration();
  
  if (raw_position < 0 || raw_duration < 0) {
    return OperationResult::InvalidData;
  }
  
  int position = static_cast<int>(round(raw_position));
  int duration = static_cast<int>(round(raw_duration));
  
  if (!ValidationUtils::IsValidPosition(position, duration) || !ValidationUtils::IsValidDuration(duration)) {
    return OperationResult::InvalidData;
  }

  auto now = std::chrono::system_clock::now();
  current_state_.start_time = now;
  
  discord_presence_.startTimestamp = std::chrono::duration_cast<std::chrono::seconds>(
                                    now.time_since_epoch()).count();

  std::wstring url = player.GetInfo().Get<std::wstring>(Aimp::FileManager::FileInfo::Props::kFileName);
  bool is_url = (url.compare(0, 7, L"http://") == 0 || url.compare(0, 8, L"https://") == 0);

  if (settings.timestamp && !is_url) {
    if (duration > 0 && duration > position) {
      discord_presence_.endTimestamp = discord_presence_.startTimestamp + duration - position;
      current_state_.end_time = now + std::chrono::seconds(duration - position);
    }
  } else {
    discord_presence_.startTimestamp -= position;
    current_state_.start_time = now - std::chrono::seconds(position);
  }
  
  return OperationResult::Success;
}

AimpDiscordPresence::OperationResult AimpDiscordPresence::UpdateDiscordPresence() {
  if (!is_initialized_) {
    return OperationResult::DiscordNotRunning;
  }
  
  if (!current_state_.is_valid) {
    return OperationResult::InvalidData;
  }
  
  Discord_UpdatePresence(&discord_presence_);
  return OperationResult::Success;
}
