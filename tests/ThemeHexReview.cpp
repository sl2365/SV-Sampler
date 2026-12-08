// Standalone C++17 parser checks. Does not require JUCE.
#include "ThemeHex.h"
#include <cassert>
#include <cstdio>
#include <iostream>
using samplerTheme::parseThemeHex;
int main()
{
    assert(parseThemeHex("#000000")==0xff000000u);
    assert(parseThemeHex("FFFFFF")==0xffffffffu);
    assert(parseThemeHex("aBcDeF")==0xffabcdefu);
    for(auto invalid:{"", "#", "#123", "12345", "1234567", "##123456", "GG0000", "0x123456", "12345678", " 123456", "123456 "})
        assert(!parseThemeHex(invalid));
    for(unsigned rgb=0;rgb<0x1000000u;rgb+=251u)
    {
        char code[8]; std::snprintf(code,sizeof(code),"#%06X",rgb);
        assert(parseThemeHex(code)==(0xff000000u|rgb));
        assert(parseThemeHex(code+1)==(0xff000000u|rgb));
    }
    std::cout << "PASS: 133,684 RGB parse comparisons and invalid input checks\n";
}
