#pragma once

#include <iosfwd>
#include <landstalker/main/StringData.h>

namespace StringTableIO
{
    void Read(std::istream& input, Landstalker::StringData& data, Landstalker::StringData::Type mode);
    void Write(std::ostream& output, const Landstalker::StringData& data, Landstalker::StringData::Type mode);
}
