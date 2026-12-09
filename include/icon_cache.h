#ifndef _3D_SHELL_ICON_CACHE_H
#define _3D_SHELL_ICON_CACHE_H

#include <string>
#include <vector>
#include <3ds.h>
#include <citro2d.h>

namespace IconCache {
    /* Initialize the icon cache system */
    void Init(void);
    
    /* Load icon data from .3dsx file */
    bool LoadFrom3DSX(const std::string &path, C2D_Image *outImage, std::string *outName);
    
    /* Save icon data to cache file */
    bool SaveToCache(const std::string &path, const C2D_Image &image, const std::string &name);
    
    /* Load icon data from cache file */
    bool LoadFromCache(const std::string &path, C2D_Image *outImage, std::string *outName);
    
    /* Clear the icon cache */
    void Clear(void);
}

#endif