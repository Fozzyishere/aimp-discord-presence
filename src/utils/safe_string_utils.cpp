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

#include "safe_string_utils.h"
#include <windows.h>
#include <algorithm>
#include <codecvt>
#include <locale>

std::mutex SafeStringUtils::conversion_mutex_;

SafeStringUtils::SafeStringConverter::SafeStringConverter(const std::wstring& input) 
  : buffer_(nullptr), size_(0) {
  
  if (input.empty()) {
    return;
  }
  
  int required_size = WideCharToMultiByte(CP_UTF8, 0, input.c_str(), -1, nullptr, 0, nullptr, nullptr);
  if (required_size <= 0) {
    return;
  }
  
  buffer_ = std::make_unique<char[]>(required_size);
  size_ = WideCharToMultiByte(CP_UTF8, 0, input.c_str(), -1, buffer_.get(), required_size, nullptr, nullptr);
  
  if (size_ <= 0) {
    buffer_.reset();
    size_ = 0;
  }
}

std::string SafeStringUtils::ToStringSafe(const std::wstring& input) {
  std::lock_guard<std::mutex> lock(conversion_mutex_);
  
  if (input.empty()) {
    return std::string();
  }
  
  SafeStringConverter converter(input);
  if (converter.IsValid()) {
    return std::string(converter.c_str());
  }
  
  return std::string();
}

std::wstring SafeStringUtils::ToWStringSafe(const std::string& input) {
  std::lock_guard<std::mutex> lock(conversion_mutex_);
  
  if (input.empty()) {
    return std::wstring();
  }
  
  int required_size = MultiByteToWideChar(CP_UTF8, 0, input.c_str(), -1, nullptr, 0);
  if (required_size <= 0) {
    return std::wstring();
  }
  
  std::wstring result(required_size - 1, L'\0');
  int converted_size = MultiByteToWideChar(CP_UTF8, 0, input.c_str(), -1, &result[0], required_size);
  
  if (converted_size <= 0) {
    return std::wstring();
  }
  
  return result;
}

bool SafeStringUtils::ValidateUtf8(const std::string& input) {
  if (input.empty()) {
    return true;
  }
  
  try {
    std::wstring_convert<std::codecvt_utf8<wchar_t>> converter;
    converter.from_bytes(input);
    return true;
  } catch (const std::range_error&) {
    return false;
  }
}

std::string SafeStringUtils::EnsureUtf8(const std::string& input) {
  if (ValidateUtf8(input)) {
    return input;
  }
  
  std::string result;
  result.reserve(input.length());
  
  for (char c : input) {
    if (static_cast<unsigned char>(c) < 128) {
      result += c;
    } else {
      result += '?';
    }
  }
  
  return result;
}