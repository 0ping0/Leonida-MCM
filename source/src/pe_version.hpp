#pragma once
// Only PE/COFF headers and RT_VERSION metadata; never loads or executes a plugin.
namespace mcm::pe {
using Bytes=std::vector<uint8_t>;
inline uint16_t u16(const Bytes& b,size_t p){return uint16_t(b[p])|uint16_t(b[p+1])<<8;}
inline uint32_t u32(const Bytes& b,size_t p){return uint32_t(u16(b,p))|uint32_t(u16(b,p+2))<<16;}
inline std::string four(uint32_t hi,uint32_t lo){return std::to_string(hi>>16)+"."+std::to_string(hi&65535)+"."+std::to_string(lo>>16)+"."+std::to_string(lo&65535);}
struct Reader {
    uint64_t size=0;size_t budget=65536;
#if defined(_WIN32)
    HANDLE file=INVALID_HANDLE_VALUE;
    explicit Reader(const std::filesystem::path& p){
        file=CreateFileW(p.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,
                         FILE_ATTRIBUTE_NORMAL|FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
        if(file==INVALID_HANDLE_VALUE)return;
        BY_HANDLE_FILE_INFORMATION info{};
        if(GetFileInformationByHandle(file,&info)&&GetFileType(file)==FILE_TYPE_DISK&&
           !(info.dwFileAttributes&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_DIRECTORY)))
            size=(uint64_t(info.nFileSizeHigh)<<32)|info.nFileSizeLow;
    }
    ~Reader(){if(file!=INVALID_HANDLE_VALUE)CloseHandle(file);}
    Reader(const Reader&)=delete;Reader& operator=(const Reader&)=delete;
#else
    std::ifstream file;
    explicit Reader(const std::filesystem::path& p):file(p,std::ios::binary){
        if(!file)return;file.seekg(0,std::ios::end);auto n=file.tellg();if(n>=0)size=uint64_t(n);
    }
#endif
    Bytes read(uint64_t at,size_t n){
        if(!n||size>128ull*1024*1024||at>size||n>size-at||n>budget)return {};
        budget-=n;Bytes data(n);
#if defined(_WIN32)
        LARGE_INTEGER pos{};pos.QuadPart=static_cast<LONGLONG>(at);DWORD got=0;
        if(!SetFilePointerEx(file,pos,nullptr,FILE_BEGIN)||!ReadFile(file,data.data(),DWORD(n),&got,nullptr)||got!=n)return {};
#else
        file.clear();file.seekg(static_cast<std::streamoff>(at));
        if(!file.read(reinterpret_cast<char*>(data.data()),static_cast<std::streamsize>(n)))return {};
#endif
        return data;
    }
};
inline std::string fixed(const Bytes& b){
    constexpr char key[]="VS_VERSION_INFO";
    constexpr size_t value=(6+sizeof(key)*2+3)&~size_t(3);
    if(b.size()<value+52||u16(b,0)<value+52||u16(b,2)!=52||u16(b,4)!=0)return {};
    for(size_t i=0;i<sizeof(key);++i)if(u16(b,6+i*2)!=uint8_t(key[i]))return {};
    if(u32(b,value)!=0xfeef04bd||u32(b,value+4)!=0x00010000)return {};
    const auto fhi=u32(b,value+8),flo=u32(b,value+12),phi=u32(b,value+16),plo=u32(b,value+20);
    if(fhi||flo)return four(fhi,flo);
    if(phi||plo)return four(phi,plo);
    return {};
}
inline std::string version(const std::filesystem::path& path){
    if(!ordinary(path,false,false))return {};
    Reader r(path);
    auto dos=r.read(0,64);if(dos.size()!=64||u16(dos,0)!=0x5a4d)return {};
    uint64_t off=u32(dos,60);if(off<64||off>1024*1024)return {};
    auto coff=r.read(off,24);if(coff.size()!=24||u32(coff,0)!=0x4550||!(u16(coff,22)&2))return {};
    const auto count=u16(coff,6),os=u16(coff,20);
    if(!count||count>96||os<112||os>512)return {};
    auto opt=r.read(off+24,os);if(opt.size()!=os)return {};
    const auto magic=u16(opt,0);size_t data=magic==0x20b?112:magic==0x10b?96:0;
    if(!data||os<data+24||u32(opt,data-4)<3)return {};
    const auto rv=u32(opt,data+16),rs=u32(opt,data+20);
    if(!rv||rs<16||rs>32u*1024*1024)return {};
    auto sections=r.read(off+24+os,size_t(count)*40);if(sections.size()!=size_t(count)*40)return {};
    auto raw=[&](uint64_t address,uint64_t n)->std::optional<uint64_t>{
        std::optional<uint64_t> found;
        for(size_t i=0;i<sections.size();i+=40){
            const auto v=u32(sections,i+12),bytes=u32(sections,i+16),start=u32(sections,i+20);
            if(address<v||address-v>bytes||n>bytes-(address-v))continue;
            uint64_t at=uint64_t(start)+(address-v);
            if(at>r.size||n>r.size-at||found)return {};
            found=at;
        }
        return found;
    };
    auto base=raw(rv,rs);if(!base)return {};
    auto resource=[&](uint32_t pos,size_t n){return pos<=rs&&n<=rs-pos?r.read(*base+pos,n):Bytes{};};
    auto entries=[&](uint32_t at,size_t max)->Bytes{
        auto head=resource(at,16);if(head.size()!=16)return {};
        size_t n=size_t(u16(head,12))+u16(head,14);if(!n||n>max||at>rs-16)return {};
        return resource(at+16,n*8);
    };
    auto child=[&](uint32_t at,uint32_t id)->std::optional<uint32_t>{
        auto e=entries(at,256);std::optional<uint32_t> result;
        for(size_t i=0;i<e.size();i+=8)if(u32(e,i)==id){
            auto next=u32(e,i+4);if(!(next&0x80000000)||result)return {};result=next&0x7fffffff;
        }
        return result;
    };
    auto type=child(0,16);if(!type||!*type)return {};
    auto name=child(*type,1);if(!name||!*name||*name==*type)return {};
    auto languages=entries(*name,16);if(languages.empty())return {};
    std::string answer;
    for(size_t i=0;i<languages.size();i+=8){
        if(u32(languages,i)&0x80000000)return {};
        auto pos=u32(languages,i+4);if(pos&0x80000000)return {};
        auto leaf=resource(pos,16);if(leaf.size()!=16)return {};
        auto n=u32(leaf,4);if(n<92||n>65535)return {};
        const auto address=u32(leaf,0);if(address<rv||uint64_t(address)-rv>rs||n>rs-(uint64_t(address)-rv))return {};
        auto at=raw(address,n);if(!at)return {};
        auto prefix=r.read(*at,92);if(prefix.size()!=92||u16(prefix,0)>n)return {};
        auto v=fixed(prefix);if(v.empty()||(!answer.empty()&&v!=answer))return {};
        answer=std::move(v);
    }
    return answer;
}
}
