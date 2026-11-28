// Extracted portable parser from frozen local Veyra; Windows storage/hash helpers omitted.
#include "veyra/engine/ColorLut.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <sstream>
namespace veyra::engine {
namespace {
std::string trim(std::string s){
    const auto first=s.find_first_not_of(" \t\r\n");
    if(first==std::string::npos)return {};
    const auto last=s.find_last_not_of(" \t\r\n");
    return s.substr(first,last-first+1);
}
bool parseFloat(const std::string& text,float& value){
    if(text.empty())return false;
    char* end=nullptr;
    const float parsed=std::strtof(text.c_str(),&end);
    if(end==text.c_str()||*end||!std::isfinite(parsed))return false;
    value=parsed;
    return true;
}
bool parseInt(const std::string& text,int& value){
    if(text.empty())return false;
    char* end=nullptr;
    const long parsed=std::strtol(text.c_str(),&end,10);
    if(end==text.c_str()||*end||parsed<1||parsed>4096)return false;
    value=int(parsed);
    return true;
}
}
ColorLutData parseCube(std::string_view text){
    ColorLutData lut;
    int size1d=0,size3d=0;
    double domainMin[3]={0,0,0},domainMax[3]={1,1,1};
    std::vector<std::array<float,3>> rows;
    std::istringstream stream{std::string(text)};
    std::string line;
    while(std::getline(stream,line)){
        const auto comment=line.find('#');
        if(comment!=std::string::npos)line.resize(comment);
        line=trim(line);
        if(line.empty())continue;
        std::istringstream fields(line);
        std::string keyword;
        fields>>keyword;
        if(keyword=="TITLE"){
            std::string rest=trim(line.substr(5));
            if(rest.size()>=2&&rest.front()=='"'&&rest.back()=='"')rest=rest.substr(1,rest.size()-2);
            lut.title=rest;
        }else if(keyword=="LUT_1D_SIZE"){
            std::string value;fields>>value;
            if(!parseInt(value,size1d)||size1d<2||size1d>4096)return {};
        }else if(keyword=="LUT_3D_SIZE"){
            std::string value;fields>>value;
            if(!parseInt(value,size3d)||size3d<2||size3d>64)return {};
        }else if(keyword=="DOMAIN_MIN"||keyword=="DOMAIN_MAX"){
            double values[3]{};
            for(int i=0;i<3;++i){std::string value;fields>>value;float parsed=0;if(!parseFloat(value,parsed))return {};values[i]=parsed;}
            if(keyword=="DOMAIN_MIN")for(int i=0;i<3;++i)domainMin[i]=values[i];
            else for(int i=0;i<3;++i)domainMax[i]=values[i];
        }else{
            // A data row: three floats. The keyword extraction above already
            // consumed the first component.
            std::array<float,3> row{};
            float parsed[3]{};
            if(!parseFloat(keyword,parsed[0]))return {};
            for(int i=1;i<3;++i){std::string value;fields>>value;if(!parseFloat(value,parsed[i]))return {};}
            std::string extra;
            if(fields>>extra)return {};
            for(int i=0;i<3;++i)row[std::size_t(i)]=parsed[i];
            rows.push_back(row);
        }
    }
    for(int i=0;i<3;++i)if(!(domainMax[i]>domainMin[i]))return {};
    for(int i=0;i<3;++i){lut.domainMin[i]=domainMin[i];lut.domainMax[i]=domainMax[i];}
    if(size3d){
        const std::size_t expected=std::size_t(size3d)*std::size_t(size3d)*std::size_t(size3d);
        if(rows.size()!=expected)return {};
        lut.size=size3d;
        lut.rgb.resize(expected*3);
        for(std::size_t i=0;i<expected;++i)for(int c=0;c<3;++c)lut.rgb[i*3+std::size_t(c)]=rows[i][std::size_t(c)];
        return lut;
    }
    if(size1d){
        if(rows.size()!=std::size_t(size1d))return {};
        // Expand a 1D LUT to a 32^3 grid so the shader keeps one code path: the
        // three output ports come from the same ramp.
        ColorLutData ramp;ramp.size=size1d;ramp.rgb.resize(std::size_t(size1d)*3);
        for(std::size_t i=0;i<std::size_t(size1d);++i)for(int c=0;c<3;++c)ramp.rgb[i*3+std::size_t(c)]=rows[i][std::size_t(c)];
        const int expanded=32;
        lut.size=expanded;lut.title=std::move(ramp.title);
        lut.rgb.resize(std::size_t(expanded)*expanded*expanded*3);
        for(int r=0;r<expanded;++r)for(int g=0;g<expanded;++g)for(int b=0;b<expanded;++b){
            const std::size_t index=(std::size_t(b)*expanded*expanded+std::size_t(g)*expanded+std::size_t(r))*3;
            const double coord[3]={double(r)/(expanded-1),double(g)/(expanded-1),double(b)/(expanded-1)};
            for(int c=0;c<3;++c){
                const double x=coord[c]*(size1d-1);
                const int i0=std::min(int(x),size1d-2<0?0:size1d-2),i1=std::min(i0+1,size1d-1);
                const double f=x-i0;
                lut.rgb[index+std::size_t(c)]=float(ramp.rgb[std::size_t(i0)*3+std::size_t(c)]*(1-f)+ramp.rgb[std::size_t(i1)*3+std::size_t(c)]*f);
            }
        }
        return lut;
    }
    return {};
}
ColorLutData normalizeCubeDomain(const ColorLutData& lut){
    if(!lut.valid())return {};
    // The grid index i/(n-1) already corresponds to the declared DOMAIN span, so
    // the shader's 0..1 coordinate maps onto the domain without a resample: only
    // the bookkeeping fields are reset so callers see a normalised LUT.
    ColorLutData out=lut;
    out.domainMin[0]=out.domainMin[1]=out.domainMin[2]=0;
    out.domainMax[0]=out.domainMax[1]=out.domainMax[2]=1;
    return out;
}
} // namespace veyra::engine
