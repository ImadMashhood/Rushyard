#pragma once
#include "Rosters.h"
namespace Yard {
struct Skill
{
    int pass=70, hands=70, cover=70, tackle=70, secure=70;
    // Game balance estimates. Higher pocket security means fewer strips.
    int moving=70, pocket=70, jump=70, impact=70;
    // Change of direction, independent of straight-line pace and throwing on the move.
    int agility=70;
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
inline constexpr Skill Scouting[ClubCount][10]={
    {
        {45,57,61,94,75,33,50,84,95,62}, // Will Suckerson Jr
        {51,88,97,76,83,42,61,96,74,92}, // Derek Stingy JR
        {43,56,58,95,73,32,49,86,98,58}, // Danielle Cummer
        {90,58,50,49,71,84,78,72,48,61}, // BJ Pound
        {52,95,67,64,89,45,63,97,68,87}, // Nico Cummins
        {46,91,59,70,86,37,70,83,72,71}, // Dalton Sucks
        {47,81,90,85,77,42,55,89,93,80}, // Jalen Kweefre
        {48,82,91,86,78,40,58,90,81,86}, // Kalamari Lassiter
        {40,65,75,95,78,32,52,80,97,70}, // Azeez Albehere
        {38,46,41,77,80,25,56,54,86,44}, // Braden Dicks
    },
    {
        {55,81,57,69,97,47,73,91,70,93}, // Jonathan Swift
        {48,77,96,79,76,37,55,95,72,91}, // Sauce Gardener
        {45,70,87,80,75,34,56,87,81,77}, // Fartious Wart SR
        {39,45,40,79,82,25,51,59,89,45}, // Beenhard Rainmann
        {48,92,68,64,84,40,61,98,57,85}, // Alex Piss
        {43,52,43,76,86,29,68,52,80,41}, // Tanor Tortolini
        {37,51,45,89,79,24,46,62,94,48}, // Grover Poopwart
        {51,84,91,86,81,42,61,89,91,78}, // Cumnhim Cyminum
        {57,93,62,71,91,50,72,90,78,76}, // DidntGetMeAnyFantasyPoints Warren
        {74,62,51,67,83,85,64,96,75,86}, // Anthony Suckyason Sr.
    },
    {
        {49,85,94,89,82,40,64,88,91,81}, // Jessie Beats IX
        {40,58,62,92,78,31,53,84,96,59}, // Josh Allen III
        {92,59,53,55,81,88,82,79,54,73}, // Trevor Ballsdance
        {44,69,78,97,80,33,59,82,98,72}, // Fuksade Oldloon
        {54,88,87,70,79,48,64,99,68,95}, // Travis Barker
        {50,90,67,62,86,41,69,95,61,90}, // George Washington
        {44,76,56,65,88,39,68,84,72,88}, // Butthole Tootin
        {60,92,65,60,86,52,70,87,58,87}, // Suckomi Meyers
        {47,78,89,80,78,39,56,91,78,84}, // Jourdan Spellmirite
        {41,85,91,83,79,34,57,85,89,49}, // Antonio Cumson
    },
    {
        {48,79,59,67,93,41,70,86,65,92}, // Tony Polehard
        {38,47,42,80,82,27,58,61,84,47}, // Peter Scrotumski
        {46,88,63,60,80,38,61,94,56,86}, // Andrew Tate
        {35,46,40,77,80,26,55,62,87,43}, // JC Christian
        {42,63,76,97,79,34,54,83,99,68}, // Credric Gay
        {51,93,66,57,83,47,68,85,51,93}, // Quandale Dingle
        {39,53,53,90,75,29,52,68,95,57}, // John Sucklin-Myers
        {82,55,47,52,70,91,69,82,53,78}, // Cam Wart
        {45,74,82,88,79,36,56,82,90,72}, // Cody Farton
        {47,76,87,77,77,39,57,90,79,83}, // Cor'dale Fokk
    },
    { // Buffalo Chickens
        {94,59,51,55,84,88,88,79,61,82}, // Josh Alien
        {55,84,63,68,96,48,80,90,75,96}, // James Crook XI
        {42,61,63,92,76,35,59,81,96,61}, // Bonjour Rouusseau
        {40,50,47,80,83,33,62,66,87,45}, // Dion Across
        {49,91,65,57,84,45,67,93,53,87}, // DJ Poor
        {43,70,77,91,77,35,62,82,90,77}, // Terrel Cumtard
        {47,89,63,55,82,43,65,91,51,89}, // Khalid Shaker
        {36,46,43,76,79,29,58,62,83,42}, // Spencers Store
        {34,44,41,74,77,27,56,60,81,48}, // Connor McGrecker
        {41,72,82,82,74,35,55,85,81,79}, // Aman Hooker
    },
    { // Miami Cubans
        {42,52,49,82,85,35,64,68,89,48}, // Beer Brewer
        {47,74,81,95,81,39,66,86,94,86}, // Jordyn Woods
        {53,82,61,66,94,46,78,88,73,98}, // De'von Eye'Came
        {40,53,52,91,76,35,62,69,96,44}, // Zach Sizzler
        {40,59,61,90,74,33,57,79,94,58}, // Chop Cockinson
        {43,70,77,91,77,35,62,82,90,57}, // Jacoff Rodriguez
        {36,46,43,76,79,29,58,62,83,43}, // Patrick  Wall
        {49,78,57,62,90,42,74,84,69,88}, // Ollie Kickflip II
        {34,44,41,74,77,27,56,60,81,47}, // Laidman Proctor
        {86,51,43,47,76,80,80,71,53,84}, // Malik Willdicks
    },
    { // New England Nationalists
        {49,80,94,81,81,44,64,95,79,91}, // Christion Islamez
        {94,59,51,55,84,88,88,79,61,78}, // Drake Marvinsroom
        {40,50,47,80,83,33,62,66,87,44}, // Mike Owninu
        {40,53,52,91,76,35,62,69,96,41}, // Cumton Williams
        {49,91,65,57,84,45,67,93,53,88}, // AJ Whites
        {45,76,90,77,77,40,60,91,75,92}, // Carlton Browns VI
        {47,85,62,69,84,39,72,84,72,70}, // Hunter Deer
        {43,74,84,84,76,37,57,87,83,82}, // Kevin Bytard XII
        {34,44,41,74,77,27,56,60,81,78}, // Soup Campbell
        {47,76,55,60,88,40,72,82,67,82}, // RHhonda Stevensburg
    },
    { // New York Planes
        {49,80,90,90,82,43,63,93,89,83}, // Mikka Dikzpatrick
        {47,74,81,95,81,39,66,86,94,77}, // DeLuigi Davis
        {51,93,67,59,86,47,69,95,55,94}, // Garrett Billson
        {53,82,61,66,94,46,78,88,73,94}, // Breece Alley
        {38,48,45,78,81,31,60,64,85,43}, // Joe Trippin
        {40,59,61,90,74,33,57,79,94,54}, // David Barely
        {36,46,43,76,79,29,58,62,83,42}, // Armand Moanbou
        {49,78,57,62,90,42,74,84,69,89}, // Gaylon Allen
        {34,44,41,74,77,27,56,60,81,48}, // Dylan Fartham
        {86,51,43,47,76,80,80,71,53,57}, // Geno Dicks
    },
    { // Baltimore Murderers
        {94,59,51,55,84,88,88,79,61,99}, // Lamar Jackhim
        {55,84,63,68,96,48,80,90,75,79}, // Derrick Lewis
        {45,72,79,93,79,37,64,84,92,78}, // Roquan Shit
        {47,78,88,88,80,41,61,91,87,85}, // Bile Cumilton
        {38,51,50,89,74,33,60,67,94,43}, // Bamdi Madbukele
        {49,91,65,57,84,45,67,93,53,97}, // Gay Flowers
        {38,57,59,88,72,31,55,77,92,60}, // Trey Hendickson
        {36,46,43,76,79,29,58,62,83,47}, // Ronnie Cumley
        {34,44,41,74,77,27,56,60,81,45}, // Ryan Azul
        {41,72,86,73,73,36,56,87,71,90}, // Kate Wigglins
    },
    { // Cincinnati Bagels
        {53,95,69,61,88,49,71,97,57,97}, // Da'Mar Chase
        {94,59,51,55,84,88,88,79,61,65}, // Joe Butole
        {40,53,52,91,76,35,62,69,96,45}, // Dexter Morgan III
        {51,93,67,59,86,47,69,95,55,85}, // TShirt Piggins
        {38,48,45,78,81,31,60,64,85,42}, // Amarius Whims
        {38,51,50,89,74,33,60,67,94,43}, // Josh Allen
        {38,57,59,88,72,31,55,77,92,55}, // Boy Many
        {43,74,88,75,75,38,58,89,73,88}, // DJ Turntable II
        {47,76,55,60,88,40,72,82,67,91}, // Chase Whites
        {45,83,60,67,82,37,70,82,70,69}, // Mike Guesski
    },
    { // Cleveland Blacks
        {49,80,94,81,81,44,64,95,79,93}, // Denzel Wart
        {47,74,81,95,81,39,66,86,94,74}, // Cartson Schwishinger
        {45,72,79,93,79,37,64,84,92,77}, // Sucky WIllicums
        {51,89,66,73,88,43,76,88,76,64}, // Harold Fanny Jr
        {40,59,61,90,74,33,57,79,94,60}, // Song Verse
        {45,76,86,86,78,39,59,89,85,73}, // Grant Midic
        {36,49,48,87,72,31,58,65,92,49}, // Mason Numbers
        {36,46,43,76,79,29,58,62,83,46}, // Elgton John
        {47,76,55,60,88,40,72,82,67,89}, // Quinshon Jerkins
        {86,51,43,47,76,80,80,71,53,74}, // Deshaun Cockson
    },
    { // Pittsburgh Schmeaters
        {44,63,65,94,78,37,61,83,98,65}, // DJ Cock
        {42,55,54,93,78,37,64,71,98,43}, // Cam Gayward
        {47,78,88,88,80,41,61,91,87,85}, // Bailin Banksey
        {40,50,47,80,83,33,62,66,87,45}, // Zach Hoffman
        {45,76,90,77,77,40,60,91,75,89}, // Jamel Bean
        {51,80,59,64,92,44,76,86,71,93}, // Jaylen Ballin
        {38,57,59,88,72,31,55,77,92,61}, // Alex Dicksmith
        {47,89,63,55,82,43,65,91,51,84}, // Donkey Kong Metcalf
        {34,44,41,74,77,27,56,60,81,43}, // Kenny McCumquick
        {86,51,43,47,76,80,80,71,53,47}, // Rednose Rudolph
    },
    { // Denver Potheads
        {42,52,49,82,85,35,64,68,89,46}, // Cum Meinerz
        {42,52,49,82,85,35,64,68,89,44}, // Garett Balls
        {47,78,92,79,79,42,62,93,77,93}, // Pat Curtain II
        {42,61,63,92,76,35,59,81,96,63}, // Dik Bonito
        {38,51,50,89,74,33,60,67,94,46}, // Zach Allen
        {45,76,86,86,78,39,59,89,85,91}, // Sukinona Hotanga
        {41,68,75,89,75,33,60,80,88,71}, // Alex Singlecom
        {43,74,84,84,76,37,57,87,83,84}, // Braydon Boned
        {36,55,57,86,70,29,53,75,90,52}, // Jonathon Pooper
        {86,51,43,47,76,80,80,71,53,80}, // Bo Dix
    },
    { // Kansas City Cherokee Chicksaw Chickataw Navajo
        {42,52,49,82,85,35,64,68,89,47}, // Creed Humpfree
        {55,84,63,68,96,48,80,90,75,95}, // Kenneth Runner
        {92,57,49,53,82,86,86,77,59,83}, // Patrick Star
        {40,50,47,80,83,33,62,66,87,43}, // Gay Smith
        {49,87,64,71,86,41,74,86,74,79}, // Travis Swift
        {38,51,50,89,74,33,60,67,94,53}, // Chris Boned
        {41,68,75,89,75,33,60,80,88,73}, // True Transquill
        {47,89,63,55,82,43,65,91,51,91}, // Jasmin Rice
        {36,55,57,86,70,29,53,75,90,55}, // George Suckopolis
        {41,72,86,73,73,36,56,87,71,90}, // Mansoor Wrestler
    },
    { // Las Vegas Rappers
        {53,91,68,75,90,45,78,90,78,84}, // Brock Boswer
        {44,63,65,94,78,37,61,83,98,63}, // Maxx Cocky
        {40,50,47,80,83,33,62,66,87,43}, // Kolton Cocksy
        {40,50,47,80,83,33,62,66,87,46}, // Tyler Lindercum
        {51,80,59,64,92,44,76,86,71,95}, // Ashton Meaty
        {45,76,86,86,78,39,59,89,85,87}, // Jeremy Linn
        {43,74,88,75,75,38,58,89,73,89}, // Bigol Johnson
        {47,85,62,69,84,39,72,84,72,73}, // Micheal Meyers III
        {39,66,73,87,73,31,58,78,86,78}, // Nokobe Cream
        {86,51,43,47,76,80,80,71,53,63}, // Retardo Mendoza
    },
    { // Los Angeles Richers
        {49,80,90,90,82,43,63,93,89,85}, // Dawin James Jr
        {42,52,49,82,85,35,64,68,89,43}, // Rashad Plater
        {40,50,47,80,83,33,62,66,87,45}, // Joe ALtaccount
        {42,61,63,92,76,35,59,81,96,59}, // Khalil Cack
        {45,76,86,86,78,39,59,89,85,83}, // Thomas Jefferson
        {51,80,59,64,92,44,76,86,71,90}, // O'Mario Hampton
        {47,89,63,55,82,43,65,91,51,94}, // Laid McCocky
        {41,68,75,89,75,33,60,80,88,73}, // Daiyan Penly
        {41,72,86,73,73,36,56,87,71,85}, // Dante Infernoson
        {86,51,43,47,76,80,80,71,53,74}, // Justin Squirther
    },
};
}
