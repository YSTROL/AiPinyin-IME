#pragma once
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <msctf.h>
#include <inputscope.h>
#include <string>
#include <utility>
inline constexpr GUID serviceId={0x3ee36a61,0xb11e,0x4ac6,{0x90,0xd1,0xf9,0xd0,0xa0,0xa7,0xfc,0x12}};
inline constexpr GUID profileId={0xd92fb443,0xd279,0x4629,{0xaf,0x65,0xdc,0x9a,0x41,0xa0,0x18,0x30}};
template<class T> struct Ptr{
    T*p=nullptr; Ptr()=default;Ptr(const Ptr&)=delete;~Ptr(){reset();}void reset(T*v=nullptr){auto old=std::exchange(p,v);if(old)old->Release();}
    T*operator->()const{return p;}operator T*()const{return p;}T**out(){reset();return &p;}
};
inline std::wstring wide(const std::string&s){if(s.empty())return {};int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.data(),s.size(),nullptr,0);std::wstring r(n,0);if(n)MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.data(),s.size(),r.data(),n);return r;}
inline std::string utf8(const std::wstring&s){int n=WideCharToMultiByte(CP_UTF8,0,s.data(),s.size(),nullptr,0,nullptr,nullptr);std::string r(n,0);if(n)WideCharToMultiByte(CP_UTF8,0,s.data(),s.size(),r.data(),n,nullptr,nullptr);return r;}
