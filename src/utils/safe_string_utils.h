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

#ifndef AIMPDISCORDPRESENCE_SRC_SAFE_STRING_UTILS_H_
#define AIMPDISCORDPRESENCE_SRC_SAFE_STRING_UTILS_H_

#include <string>
#include <memory>
#include <mutex>
#include "utils.h"

class SafeStringUtils : public Utils {
 public:
  class SafeStringConverter {
   private:
    std::unique_ptr<char[]> buffer_;
    int size_;
    
   public:
    explicit SafeStringConverter(const std::wstring& input);
    SafeStringConverter(const SafeStringConverter&) = delete;
    SafeStringConverter& operator=(const SafeStringConverter&) = delete;
    SafeStringConverter(SafeStringConverter&&) = default;
    SafeStringConverter& operator=(SafeStringConverter&&) = default;
    
    const char* c_str() const { return buffer_.get(); }
    bool IsValid() const { return buffer_ != nullptr && size_ > 0; }
    int Size() const { return size_; }
  };

  static std::string ToStringSafe(const std::wstring& input);
  static std::wstring ToWStringSafe(const std::string& input);
  static bool ValidateUtf8(const std::string& input);
  static std::string EnsureUtf8(const std::string& input);
  
 private:
  static std::mutex conversion_mutex_;
};

#endif  // AIMPDISCORDPRESENCE_SRC_SAFE_STRING_UTILS_H_