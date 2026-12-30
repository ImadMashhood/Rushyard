#include "Misc/Base64.h"

// Name overrides use original pool IDs so trades and position swaps are harmless.
FString AYardHUD::RosterName(int Id) const
{
    if(!EditedNames[Id].IsEmpty())return EditedNames[Id];
    return UTF8_TO_TCHAR(Yard::Players[Id/10][Id%10].name);
}

void AYardHUD::ReadRoster()
{
    const FString Path=FPaths::ProjectContentDir()/TEXT("League/Names.tsv");
    TArray<FString> Rows;
    if(IFileManager::Get().FileExists(*Path) && !FFileHelper::LoadFileToStringArray(Rows,*Path))return;
    for(auto& Name:EditedNames)Name.Reset();
    for(auto& Patch:BackPrint)Patch.Reset();
    for(const auto& Row:Rows)
    {
        TArray<FString> Fields;
        Row.ParseIntoArray(Fields,TEXT("\t"),false);
        if(Fields.Num()!=3 || Fields[1].IsEmpty() || Fields[1].Len()>80 || !Fields[0].IsNumeric())continue;
        const int Id=FCString::Atoi(*Fields[0]);
        if(Id<0 || Id>=Yard::PoolCount)continue;
        TArray<uint8> Patch;
        if(!FBase64::Decode(Fields[2],Patch) || Patch.Num()<12)continue;
        FMemoryReader Reader(Patch);
        int32 Side=0,Vertices=0,Indices=0;
        Reader<<Side<<Vertices<<Indices;
        if(Side!=-1 || Vertices<=0 || Vertices>50000 || Indices<=0 || Indices>150000 ||
           Indices%3 || Patch.Num()!=12+12*Vertices+4*Indices)continue;
        Reader.Seek(12+12*Vertices);
        bool Valid=true;
        for(int N=0;N<Indices;++N)
        {
            int32 Index=0;
            Reader<<Index;
            if(Index<0 || Index>=Vertices){Valid=false;break;}
        }
        if(!Valid)continue;
        EditedNames[Id]=Fields[1];
        BackPrint[Id]=MoveTemp(Patch);
        UE_LOG(LogTemp,Display,TEXT("Roster change loaded for player %d"),Id);
    }
    for(int& Key:DressedKey)Key=0;
    for(int& Key:KitIDs)Key=-1;
}
