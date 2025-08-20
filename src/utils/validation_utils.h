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

#ifndef AIMPDISCORDPRESENCE_SRC_VALIDATION_UTILS_H_
#define AIMPDISCORDPRESENCE_SRC_VALIDATION_UTILS_H_

#include <string>
#include <regex>

class ValidationUtils {
 public:
  static bool IsValidUrl(const std::string& url);
  static bool IsValidApplicationId(int64_t app_id);
  static std::string SanitizeString(const std::string& input, size_t max_length = 128);
  static bool IsWithinBounds(int value, int min_val, int max_val);
  static bool IsValidImageUrl(const std::string& url);
  static bool IsValidDuration(int duration);
  static bool IsValidPosition(int position, int duration);
  
 private:
  static const std::regex url_regex_;
  static const std::regex image_url_regex_;
};

#endif  // AIMPDISCORDPRESENCE_SRC_VALIDATION_UTILS_H_