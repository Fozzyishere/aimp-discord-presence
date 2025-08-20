//  Copyright (c) 2025 Fozzyishere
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

#include "validation_utils.h"
#include <algorithm>

const std::regex ValidationUtils::url_regex_(
    R"(^https?://[-A-Za-z0-9+&@#/%?=~_|!:,.;]*[-A-Za-z0-9+&@#/%=~_|]$)");

const std::regex ValidationUtils::image_url_regex_(
    R"(^https?://.*\.(jpg|jpeg|png|gif|webp)(\?.*)?$)",
    std::regex_constants::icase);

bool ValidationUtils::IsValidUrl(const std::string& url) {
  if (url.empty() || url.length() > 2048) {
    return false;
  }
  
  try {
    return std::regex_match(url, url_regex_);
  } catch (const std::regex_error&) {
    return false;
  }
}

bool ValidationUtils::IsValidApplicationId(int64_t app_id) {
  return app_id > 0 && app_id <= 9223372036854775807LL;
}

std::string ValidationUtils::SanitizeString(const std::string& input, size_t max_length) {
  if (input.empty()) {
    return input;
  }
  
  std::string result = input;
  
  std::replace_if(result.begin(), result.end(), 
                  [](char c) { return c < 32 || c > 126; }, ' ');
  
  if (result.length() > max_length) {
    result = result.substr(0, max_length);
  }
  
  while (!result.empty() && result.back() == ' ') {
    result.pop_back();
  }
  
  return result;
}

bool ValidationUtils::IsWithinBounds(int value, int min_val, int max_val) {
  return value >= min_val && value <= max_val;
}

bool ValidationUtils::IsValidImageUrl(const std::string& url) {
  if (!IsValidUrl(url)) {
    return false;
  }
  
  if (url.find("a-n.vercel.app") != std::string::npos) {
    return true;
  }
  
  try {
    return std::regex_match(url, image_url_regex_);
  } catch (const std::regex_error&) {
    return false;
  }
}

bool ValidationUtils::IsValidDuration(int duration) {
  return duration >= 0 && duration <= 86400;
}

bool ValidationUtils::IsValidPosition(int position, int duration) {
  return position >= 0 && (duration <= 0 || position <= duration);
}