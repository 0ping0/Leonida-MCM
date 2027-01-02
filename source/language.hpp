#pragma once
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <optional>
#include <chrono>
#include <iterator>
#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shlobj.h>
#endif

#include <leonida/localization.hpp>
namespace mcm {
inline std::filesystem::path user_settings_dir(){
#if defined(_WIN32)
    wchar_t buffer[32768]{};
    // Known local profile first, environment fallback only when the shell
    // folder API is unavailable. Never write into a guessed game directory.
    if(SHGetFolderPathW(nullptr,CSIDL_LOCAL_APPDATA,nullptr,SHGFP_TYPE_CURRENT,buffer)!=S_OK||!*buffer){
        auto n=GetEnvironmentVariableW(L"LOCALAPPDATA",buffer,DWORD(std::size(buffer)));
        if(!n||n>=std::size(buffer))return {};
    }
    std::filesystem::path base(buffer);
    if(!base.is_absolute())return {};
    return base/L"LeonidaMCM";
#else
    return {};
#endif
}
inline bool ordinary(const std::filesystem::path& p,bool directory,bool missing){
#if defined(_WIN32)
    auto a=GetFileAttributesW(p.c_str());
    if(a==INVALID_FILE_ATTRIBUTES){auto e=GetLastError();return missing&&(e==ERROR_FILE_NOT_FOUND||e==ERROR_PATH_NOT_FOUND);}
    return !(a&FILE_ATTRIBUTE_REPARSE_POINT)&&bool(a&FILE_ATTRIBUTE_DIRECTORY)==directory;
#else
    std::error_code e;auto a=std::filesystem::symlink_status(p,e);
    if(a.type()==std::filesystem::file_type::not_found)return missing;
    if(e)return false;
    return directory?std::filesystem::is_directory(a):std::filesystem::is_regular_file(a);
#endif
}
inline std::optional<Language> load_language(const std::filesystem::path& dir)noexcept{
    try{
        if(dir.empty()||!dir.is_absolute()||!ordinary(dir,true,false))return {};
        auto p=dir/"language.txt";if(!ordinary(p,false,false))return {};
        char b[16]{};size_t n=0;
#if defined(_WIN32)
        HANDLE f=CreateFileW(p.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL|FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
        if(f==INVALID_HANDLE_VALUE)return {};
        BY_HANDLE_FILE_INFORMATION info{};DWORD got=0;
        bool ok=GetFileInformationByHandle(f,&info)&&!(info.dwFileAttributes&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_DIRECTORY))&&
            info.nFileSizeHigh==0&&info.nFileSizeLow<=sizeof b&&ReadFile(f,b,sizeof b,&got,nullptr);
        CloseHandle(f);if(!ok)return {};n=got;
#else
        std::ifstream f(p,std::ios::binary);if(!f)return {};
        f.read(b,sizeof b);n=static_cast<size_t>(f.gcount());if(n==sizeof b&&!f.eof())return {};
#endif
        std::string_view v(b,n);
        if(v.ends_with("\n"))v.remove_suffix(1);
        if(v.ends_with("\r"))v.remove_suffix(1);
        return parse_language(v);
    }catch(...){}
    return {};
}
inline bool save_language(const std::filesystem::path& dir,Language l,std::string* detail=nullptr)noexcept{
    auto fail=[&](std::string_view stage,unsigned long error=0)noexcept{
        if(detail)try{*detail=std::string(stage);if(error)*detail+=" error="+std::to_string(error);}catch(...){}
        return false;
    };
    try{
        if(dir.empty()||!dir.is_absolute())return fail("local profile unavailable");
        if(!ordinary(dir,true,true))return fail("settings directory not ordinary");
        std::error_code e;
        if(!ordinary(dir,true,false)){std::filesystem::create_directory(dir,e);if(e||!ordinary(dir,true,false))return fail("create settings directory",e.value());}
        auto dest=dir/"language.txt";if(!ordinary(dest,false,true))return fail("language file not ordinary");
        if(!language_valid(int(l)))return fail("invalid language");
        const auto token=std::string(language_code(l))+"\n";
        auto tmp=dir/("language.tmp."+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
#if defined(_WIN32)
        HANDLE f=CreateFileW(tmp.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL|FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
        if(f==INVALID_HANDLE_VALUE)return fail("create temporary file",GetLastError());
        DWORD written=0;bool ok=WriteFile(f,token.data(),static_cast<DWORD>(token.size()),&written,nullptr)&&written==token.size()&&FlushFileBuffers(f);
        DWORD error=ok?0:GetLastError();CloseHandle(f);
        if(!ok){DeleteFileW(tmp.c_str());return fail("write/flush language file",error);}
        if(!ordinary(dest,false,true)){DeleteFileW(tmp.c_str());return fail("language destination changed");}
        if(!MoveFileExW(tmp.c_str(),dest.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)){
            error=GetLastError();DeleteFileW(tmp.c_str());return fail("atomic replace language file",error);
        }
#else
        if(!ordinary(tmp,false,true)||std::filesystem::exists(tmp))return fail("temporary file not ordinary");
        {std::ofstream f(tmp,std::ios::binary|std::ios::trunc);f.write(token.data(),static_cast<std::streamsize>(token.size()));f.flush();
         if(!f){std::filesystem::remove(tmp,e);return fail("write/flush language file");}}
        if(!ordinary(dest,false,true)){std::filesystem::remove(tmp,e);return fail("language destination changed");}
        std::filesystem::rename(tmp,dest,e);if(e){auto code=e.value();std::filesystem::remove(tmp,e);return fail("atomic replace language file",code);}
#endif
        // Only acknowledge the preference when the exact stored token can be
        // reopened and decoded. This does not read other files.
        if(load_language(dir)!=l)return fail("language read-after-write verification failed");
        if(detail)detail->clear();return true;
    }catch(...){return fail("language persistence exception");}
}

} // namespace mcm

