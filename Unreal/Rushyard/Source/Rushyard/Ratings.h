#pragma once
namespace Yard {
struct Skill
{
    int pass=70, hands=70, cover=70, tackle=70, secure=70;
    // Game balance estimates. Higher pocket security means fewer strips.
    int moving=70, pocket=70, jump=70, impact=70;
    float vertical() const { return .55f+.006f*jump; }
    float driveHit() const { return .51f+.007f*impact; }
    // Contact before possession. A higher threshold preserves the receiver's
    // catch motion longer. Both sides still need real pad or limb contact.
    float catchPressureThreshold(const Skill& defender) const
    {
        const float resistance=.70f*secure+.30f*hands;
        const float drive=.65f*defender.impact+.35f*defender.tackle;
        const float threshold=1.f+.006f*(resistance-drive);
        return threshold<.78f?.78f:threshold>1.22f?1.22f:threshold;
    }
    float throwGrade(float speed) const
    {
        const float w=speed<.6f ? 0.f : speed>6.6f ? 1.f : (speed-.6f)/6;
        return pass+w*(moving-pass);
    }
    float stripRisk(float speed,const Skill& defender,bool quarterback) const
    {
        return speed+.05f*(defender.tackle+defender.impact)-.10f*(quarterback?pocket:secure);
    }
};
// Indexed by club and stable roster ID, never the current position.
inline constexpr Skill Scouting[4][10]={
    {
        {45,57,61,94,75,33,50,84,95}, // Will suckerson Jr
        {51,88,97,76,83,42,61,96,74}, // Derek Stingy JR
        {43,56,58,95,73,32,49,86,98}, // Danielle Cummer
        {90,58,50,49,71,84,78,72,48}, // CJ Round
        {52,95,67,64,89,45,63,97,68}, // Nico Cummins
        {46,91,59,70,86,37,70,83,72}, // Dalton Sucks
        {47,81,90,85,77,42,55,89,93}, // Bailin Pitre
        {48,82,91,86,78,40,58,90,81}, // Kalamari Lassiter
        {40,65,75,95,78,32,52,80,97}, // Azeez Albehere
        {38,46,41,77,80,25,56,54,86}, // Braden Dicks
    },
    {
        {55,81,57,69,97,47,73,91,70}, // Jonathan Swift
        {48,77,96,79,76,37,55,95,72}, // Sauce Gardener
        {45,70,87,80,75,34,56,87,81}, // Charvious Wart SR
        {39,45,40,79,82,25,51,59,89}, // Bernhard Rainmann
        {48,92,68,64,84,40,61,98,57}, // Alex Piece
        {43,52,43,76,86,29,68,52,80}, // Tanor Tortolini
        {37,51,45,89,79,24,46,62,94}, // Grove Street
        {51,84,91,86,81,42,61,89,91}, // Cumnhim Bynum
        {57,93,62,71,91,50,72,90,78}, // DidntGetMeAnyFantasyPoints Warren
        {74,62,51,67,83,85,64,96,75}, // Anthony Suckyason Sr.
    },
    {
        {49,85,94,89,82,40,64,88,91}, // Jessie Waits III
        {40,58,62,92,78,31,53,84,96}, // Josh Allen III
        {92,59,53,55,81,88,82,79,54}, // Trevor Ballsdance
        {44,69,78,97,80,33,59,82,98}, // Fuksade Oldloon
        {54,88,87,70,79,48,64,99,68}, // Travis Barker
        {50,90,67,62,86,41,69,95,61}, // George Washington
        {44,76,56,65,88,39,68,84,72}, // Butthole Tootin
        {60,92,65,60,86,52,70,87,58}, // Suckobi Meyers
        {47,78,89,80,78,39,56,91,78}, // Jourdan Spellmirite
        {41,85,91,83,79,34,57,85,89}, // Antonio San
    },
    {
        {48,79,59,67,93,41,70,86,65}, // Tony Polehard
        {38,47,42,80,82,27,58,61,84}, // Peter Scrotumski
        {46,88,63,60,80,38,61,94,56}, // Andrew Tate
        {35,46,40,77,80,26,55,62,87}, // JC Christian
        {42,63,76,97,79,34,54,83,99}, // Credric Gay
        {51,93,66,57,83,47,68,85,51}, // Quandale Dingle
        {39,53,53,90,75,29,52,68,95}, // John Frankly Diehurts
        {82,55,47,52,70,91,69,82,53}, // Cam Wart
        {45,74,82,88,79,36,56,82,90}, // Cody Farton
        {47,76,87,77,77,39,57,90,79}, // Cor'dale Fokk
    },
};
}
