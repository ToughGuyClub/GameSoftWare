#pragma once
#include <cstdint>
#include <cstring>
#include <type_traits>
#include <vector>

namespace RuntimeCache
{
    struct Writer
    {
        std::vector<unsigned char> bytes;
        template <typename T> void Put(const T& value)
        {
            static_assert(std::is_trivially_copyable<T>::value, "Cache fields must be plain data");
            const auto* p = reinterpret_cast<const unsigned char*>(&value);
            bytes.insert(bytes.end(), p, p + sizeof(T));
        }
    };

    struct Reader
    {
        explicit Reader(const std::vector<unsigned char>& data) : bytes(data)
        {
        }
        template <typename T> bool Get(T& value)
        {
            static_assert(std::is_trivially_copyable<T>::value, "Cache fields must be plain data");
            if (offset > bytes.size() || sizeof(T) > bytes.size() - offset)
            {
                return false;
            }
            std::memcpy(&value, bytes.data() + offset, sizeof(T));
            offset += sizeof(T);
            return true;
        }
        bool Done() const
        {
            return offset == bytes.size();
        }
        const std::vector<unsigned char>& bytes;
        size_t offset = 0;
    };

    // 실행 파일 옆 Cache. 크기/버전/체크섬 검증에 실패하면 생성 경로로 돌아간다.
    bool Load(const wchar_t* name, uint32_t version, std::vector<unsigned char>& bytes);
    bool Save(const wchar_t* name, uint32_t version, const std::vector<unsigned char>& bytes);
}
