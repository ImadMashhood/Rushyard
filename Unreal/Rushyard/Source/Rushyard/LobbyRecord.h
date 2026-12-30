#pragma once

// A room code locates one signed, encrypted Iroh discovery record. The
// game still authenticates with the original random per-match bridge ticket.
// https://github.com/pubky/pkarr/blob/main/design/relays.md
#include <algorithm>
#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <openssl/evp.h>
#include <openssl/rand.h>

namespace RushLobby
{
using Byte = unsigned char;
inline constexpr char Alphabet[]="ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
inline constexpr int Length=10, TicketSize=72;
inline constexpr int64_t Lifetime=900;
static_assert(sizeof(Alphabet)==33);

inline std::string NewCode()
{
    Byte Random[Length];
    if(RAND_bytes(Random,Length)!=1)return {};
    std::string Code;
    for(Byte B:Random)Code+=Alphabet[B&31];
    return Code;
}

inline bool ValidTicket(const std::string& Ticket)
{
    return Ticket.size()==TicketSize &&
        Ticket.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZ234567")==std::string::npos;
}

inline std::string Z32(const Byte* Key)
{
    constexpr char Digits[]="ybndrfg8ejkmcpqxot1uwisza345h769";
    std::string Name;
    unsigned Bits=0,Count=0;
    for(int I=0;I<32;++I)
    {
        Bits=(Bits<<8)|Key[I];
        Count+=8;
        while(Count>=5){Count-=5;Name+=Digits[(Bits>>Count)&31];}
    }
    Name+=Digits[(Bits<<(5-Count))&31];
    return Name;
}

struct Record
{
    std::string Code,Name,Body;
    std::unique_ptr<EVP_PKEY,decltype(&EVP_PKEY_free)> Signing{nullptr,EVP_PKEY_free};
    std::array<Byte,32> Encryption{};
    ~Record(){OPENSSL_cleanse(Encryption.data(),Encryption.size());}

    bool Init(const std::string& Input)
    {
        if(Input.size()!=Length || Input.find_first_not_of(Alphabet)!=std::string::npos)return false;
        Code=Input;
        Byte Keys[64];
        constexpr Byte Salt[]="Rushyard/lobby/1";
        if(EVP_PBE_scrypt(Code.data(),Length,Salt,sizeof(Salt)-1,16384,8,1,32*1024*1024,Keys,sizeof(Keys))!=1)return false;
        Signing.reset(EVP_PKEY_new_raw_private_key(EVP_PKEY_ED25519,nullptr,Keys,32));
        std::copy(Keys+32,Keys+64,Encryption.begin());
        OPENSSL_cleanse(Keys,sizeof(Keys));
        Byte Key[32];
        size_t Size=sizeof(Key);
        if(!Signing || EVP_PKEY_get_raw_public_key(Signing.get(),Key,&Size)!=1 || Size!=32)return false;
        Name=Z32(Key);
        return true;
    }

    // Only accept this fixed DNS layout, one _iroh.<key> TXT answer.
    static constexpr int NonceSize=12, TagSize=16, SealedSize=NonceSize+TicketSize+TagSize;
    static constexpr int TextSize=10+2*SealedSize;
    std::string Header()const
    {
        const Byte Start[]={0,0,0x84,0,0,0,0,1,0,0,0,0,5,'_','i','r','o','h',52};
        const Byte End[]={0,0,16,0,1,0,0,3,132,0,TextSize+1,TextSize};
        return std::string((const char*)Start,sizeof(Start))+Name+
            std::string((const char*)End,sizeof(End))+"user-data=";
    }
    static std::string Signable(uint64_t Time,const std::string& DNS)
    {
        return "3:seqi"+std::to_string(Time)+"e1:v"+std::to_string(DNS.size())+":"+DNS;
    }

    bool Publish(const std::string& Ticket,int64_t Now)
    {
        if(!Signing || !ValidTicket(Ticket) || Now<=0)return false;
        std::unique_ptr<EVP_CIPHER_CTX,decltype(&EVP_CIPHER_CTX_free)> C(EVP_CIPHER_CTX_new(),EVP_CIPHER_CTX_free);
        Byte Sealed[SealedSize];
        int Written=0,Final=0;
        if(!C || RAND_bytes(Sealed,NonceSize)!=1 ||
           EVP_EncryptInit_ex(C.get(),EVP_aes_256_gcm(),nullptr,Encryption.data(),Sealed)!=1 ||
           EVP_EncryptUpdate(C.get(),Sealed+NonceSize,&Written,(const Byte*)Ticket.data(),TicketSize)!=1 ||
           Written!=TicketSize || EVP_EncryptFinal_ex(C.get(),Sealed+NonceSize+Written,&Final)!=1 || Final!=0 ||
           EVP_CIPHER_CTX_ctrl(C.get(),EVP_CTRL_GCM_GET_TAG,TagSize,Sealed+NonceSize+TicketSize)!=1)return false;
        std::string DNS=Header();
        constexpr char Hex[]="0123456789abcdef";
        for(Byte B:Sealed){DNS+=Hex[B>>4];DNS+=Hex[B&15];}
        const uint64_t Time=uint64_t(Now)*1000000;
        const auto Message=Signable(Time,DNS);
        std::unique_ptr<EVP_MD_CTX,decltype(&EVP_MD_CTX_free)> MD(EVP_MD_CTX_new(),EVP_MD_CTX_free);
        Byte Signature[64];
        size_t Size=sizeof(Signature);
        if(!MD || EVP_DigestSignInit(MD.get(),nullptr,nullptr,nullptr,Signing.get())!=1 ||
           EVP_DigestSign(MD.get(),Signature,&Size,(const Byte*)Message.data(),Message.size())!=1 || Size!=64)return false;
        Body.assign((const char*)Signature,64);
        for(int I=7;I>=0;--I)Body+=char((Time>>(8*I))&255);
        Body+=DNS;
        return true;
    }

    std::string Resolve(const Byte* Data,size_t Size,int64_t Now)const
    {
        const auto Prefix=Header();
        if(!Signing || !Data || Size!=72+Prefix.size()+2*SealedSize || Now<=0)return {};
        uint64_t Time=0;
        for(int I=64;I<72;++I)Time=(Time<<8)|Data[I];
        if(Time>uint64_t(Now+60)*1000000 || Time<=uint64_t(Now-Lifetime)*1000000)return {};
        const std::string DNS((const char*)Data+72,Size-72);
        if(DNS.compare(0,Prefix.size(),Prefix)!=0)return {};
        const auto Message=Signable(Time,DNS);
        std::unique_ptr<EVP_MD_CTX,decltype(&EVP_MD_CTX_free)> MD(EVP_MD_CTX_new(),EVP_MD_CTX_free);
        if(!MD || EVP_DigestVerifyInit(MD.get(),nullptr,nullptr,nullptr,Signing.get())!=1 ||
           EVP_DigestVerify(MD.get(),Data,64,(const Byte*)Message.data(),Message.size())!=1)return {};
        Byte Sealed[SealedSize]={};
        for(int I=0;I<2*SealedSize;++I)
        {
            const char H=DNS[Prefix.size()+I];
            const int N=H>='0' && H<='9'?H-'0':H>='a' && H<='f'?H-'a'+10:-1;
            if(N<0)return {};
            Sealed[I/2]=Byte(Sealed[I/2]*16+N);
        }
        std::unique_ptr<EVP_CIPHER_CTX,decltype(&EVP_CIPHER_CTX_free)> C(EVP_CIPHER_CTX_new(),EVP_CIPHER_CTX_free);
        Byte Plain[TicketSize+16];
        int Written=0,Final=0;
        if(!C || EVP_DecryptInit_ex(C.get(),EVP_aes_256_gcm(),nullptr,Encryption.data(),Sealed)!=1 ||
           EVP_DecryptUpdate(C.get(),Plain,&Written,Sealed+NonceSize,TicketSize)!=1 || Written!=TicketSize ||
           EVP_CIPHER_CTX_ctrl(C.get(),EVP_CTRL_GCM_SET_TAG,TagSize,Sealed+NonceSize+TicketSize)!=1 ||
           EVP_DecryptFinal_ex(C.get(),Plain+Written,&Final)!=1 || Final!=0)return {};
        const std::string Ticket((const char*)Plain,TicketSize);
        return ValidTicket(Ticket)?Ticket:std::string{};
    }
};
}
