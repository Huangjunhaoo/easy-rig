// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include "Defaults.h"
#include <cstdlib>
#include <dlfcn.h>
#include <filesystem>
#include <sys/stat.h>
#include <vector>
#include <algorithm>
#include <stdexcept>
#include <cctype>
namespace rig::assets {
namespace fs=std::filesystem;
static const char moduleAnchor=0;
inline fs::path bundled(bool model){
    Dl_info info{};
    if(!dladdr(&moduleAnchor,&info)||!info.dli_fname)return {};
    auto dir=fs::path(info.dli_fname).parent_path();
    if(dir.filename()=="MacOS")dir=dir.parent_path()/"Resources";
    return dir/"Factory"/(model?cleanNAM:cleanIR);
}
inline bool available(const fs::path& file){
    struct stat st{};
    return !file.empty() && !::stat(file.c_str(),&st) && S_ISREG(st.st_mode)
       && st.st_size>0 && !(st.st_flags & SF_DATALESS);
}
inline std::vector<fs::path> candidates(bool model){
    std::vector<fs::path> files;
    if(const auto* home=std::getenv("HOME");home && *home){
        const fs::path root(home);
        std::error_code ec;
        fs::path installed;
        for(fs::directory_iterator it(root/localFolder,ec),end; !ec && it!=end; it.increment(ec)){
            auto ext=it->path().extension().string();
            std::transform(ext.begin(),ext.end(),ext.begin(),[](unsigned char c){return std::tolower(c);});
            if(ext!=(model?".nam":".wav") || it->path().filename().string().starts_with("."))continue;
            if(!installed.empty()){installed.clear();break;}
            installed=it->path();
        }
        if(!installed.empty())files.push_back(installed);
        const fs::path original=root/(model?legacyNAM:legacyIR);
        files.push_back(original);
        files.push_back(root/legacyFolder/original.filename());
    }
    files.push_back(bundled(model));
    return files;
}
// Validation includes model construction, channel checks and Reset. A corrupt
// local default cannot block the other slot or the bundled candidate.
template<class Init> void resolve(const std::string& requested,bool model,
                                 std::string& active, Init init){
    if(requested.empty())return;
    if(!factoryPath(requested,model)){
        if(!available(requested))throw std::runtime_error("File unavailable");
        init(fs::path(requested));active=requested;return;
    }
    for(auto& file:candidates(model)){
        if(!available(file))continue;
        try{ init(file); active=file.string(); return; }
        catch(const std::bad_alloc&){throw;}
        catch(const std::exception&){continue;}
    }
    throw std::runtime_error("Factory resources unavailable");
}
}
