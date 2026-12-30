#pragma once
#include "Rosters.h"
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
inline constexpr Skill Scouting[ClubCount][10]={
    {
        {45,57,61,94,75,33,50,84,95}, // Will Suckerson Jr
        {51,88,97,76,83,42,61,96,74}, // Derek Stingy JR
        {43,56,58,95,73,32,49,86,98}, // Danielle Cummer
        {90,58,50,49,71,84,78,72,48}, // BJ Pound
        {52,95,67,64,89,45,63,97,68}, // Nico Cummins
        {46,91,59,70,86,37,70,83,72}, // Dalton Sucks
        {47,81,90,85,77,42,55,89,93}, // Jalen Kweefre
        {48,82,91,86,78,40,58,90,81}, // Kalamari Lassiter
        {40,65,75,95,78,32,52,80,97}, // Azeez Albehere
        {38,46,41,77,80,25,56,54,86}, // Braden Dicks
    },
    {
        {55,81,57,69,97,47,73,91,70}, // Jonathan Swift
        {48,77,96,79,76,37,55,95,72}, // Sauce Gardener
        {45,70,87,80,75,34,56,87,81}, // Fartious Wart SR
        {39,45,40,79,82,25,51,59,89}, // Beenhard Rainmann
        {48,92,68,64,84,40,61,98,57}, // Alex Piss
        {43,52,43,76,86,29,68,52,80}, // Tanor Tortolini
        {37,51,45,89,79,24,46,62,94}, // Grover Poopwart
        {51,84,91,86,81,42,61,89,91}, // Cumnhim Cyminum
        {57,93,62,71,91,50,72,90,78}, // DidntGetMeAnyFantasyPoints Warren
        {74,62,51,67,83,85,64,96,75}, // Anthony Suckyason Sr.
    },
    {
        {49,85,94,89,82,40,64,88,91}, // Jessie Beats IX
        {40,58,62,92,78,31,53,84,96}, // Josh Allen III
        {92,59,53,55,81,88,82,79,54}, // Trevor Ballsdance
        {44,69,78,97,80,33,59,82,98}, // Fuksade Oldloon
        {54,88,87,70,79,48,64,99,68}, // Travis Barker
        {50,90,67,62,86,41,69,95,61}, // George Washington
        {44,76,56,65,88,39,68,84,72}, // Butthole Tootin
        {60,92,65,60,86,52,70,87,58}, // Suckomi Meyers
        {47,78,89,80,78,39,56,91,78}, // Jourdan Spellmirite
        {41,85,91,83,79,34,57,85,89}, // Antonio Cumson
    },
    {
        {48,79,59,67,93,41,70,86,65}, // Tony Polehard
        {38,47,42,80,82,27,58,61,84}, // Peter Scrotumski
        {46,88,63,60,80,38,61,94,56}, // Andrew Tate
        {35,46,40,77,80,26,55,62,87}, // JC Christian
        {42,63,76,97,79,34,54,83,99}, // Credric Gay
        {51,93,66,57,83,47,68,85,51}, // Quandale Dingle
        {39,53,53,90,75,29,52,68,95}, // John Sucklin-Myers
        {82,55,47,52,70,91,69,82,53}, // Cam Wart
        {45,74,82,88,79,36,56,82,90}, // Cody Farton
        {47,76,87,77,77,39,57,90,79}, // Cor'dale Fokk
    },
    { // Buffalo Chickens
        {94,59,51,55,84,88,88,79,61}, // Josh Alien
        {55,84,63,68,96,48,80,90,75}, // James Crook XI
        {42,61,63,92,76,35,59,81,96}, // Bonjour Rouusseau
        {40,50,47,80,83,33,62,66,87}, // Dion Across
        {49,91,65,57,84,45,67,93,53}, // DJ Poor
        {43,70,77,91,77,35,62,82,90}, // Terrel Cumtard
        {47,89,63,55,82,43,65,91,51}, // Khalid Shaker
        {36,46,43,76,79,29,58,62,83}, // Spencers Store
        {34,44,41,74,77,27,56,60,81}, // Connor McGrecker
        {41,72,82,82,74,35,55,85,81}, // Aman Hooker
    },
    { // Miami Cubans
        {42,52,49,82,85,35,64,68,89}, // Beer Brewer
        {47,74,81,95,81,39,66,86,94}, // Jordyn Woods
        {53,82,61,66,94,46,78,88,73}, // De'von Eye'Came
        {40,53,52,91,76,35,62,69,96}, // Zach Sizzler
        {40,59,61,90,74,33,57,79,94}, // Chop Cockinson
        {43,70,77,91,77,35,62,82,90}, // Jacoff Rodriguez
        {36,46,43,76,79,29,58,62,83}, // Patrick  Wall
        {49,78,57,62,90,42,74,84,69}, // Ollie Kickflip II
        {34,44,41,74,77,27,56,60,81}, // Laidman Proctor
        {86,51,43,47,76,80,80,71,53}, // Malik Willdicks
    },
    { // New England Nationalists
        {49,80,94,81,81,44,64,95,79}, // Christion Islamez
        {94,59,51,55,84,88,88,79,61}, // Drake Marvinsroom
        {40,50,47,80,83,33,62,66,87}, // Mike Owninu
        {40,53,52,91,76,35,62,69,96}, // Cumton Williams
        {49,91,65,57,84,45,67,93,53}, // AJ Whites
        {45,76,90,77,77,40,60,91,75}, // Carlton Browns VI
        {47,85,62,69,84,39,72,84,72}, // Hunter Deer
        {43,74,84,84,76,37,57,87,83}, // Kevin Bytard XII
        {34,44,41,74,77,27,56,60,81}, // Soup Campbell
        {47,76,55,60,88,40,72,82,67}, // RHhonda Stevensburg
    },
    { // New York Planes
        {49,80,90,90,82,43,63,93,89}, // Mikka Dikzpatrick
        {47,74,81,95,81,39,66,86,94}, // DeLuigi Davis
        {51,93,67,59,86,47,69,95,55}, // Garrett Billson
        {53,82,61,66,94,46,78,88,73}, // Breece Alley
        {38,48,45,78,81,31,60,64,85}, // Joe Trippin
        {40,59,61,90,74,33,57,79,94}, // David Barely
        {36,46,43,76,79,29,58,62,83}, // Armand Moanbou
        {49,78,57,62,90,42,74,84,69}, // Gaylon Allen
        {34,44,41,74,77,27,56,60,81}, // Dylan Fartham
        {86,51,43,47,76,80,80,71,53}, // Geno Dicks
    },
    { // Baltimore Murderers
        {94,59,51,55,84,88,88,79,61}, // Lamar Jackhim
        {55,84,63,68,96,48,80,90,75}, // Derrick Lewis
        {45,72,79,93,79,37,64,84,92}, // Roquan Shit
        {47,78,88,88,80,41,61,91,87}, // Bile Cumilton
        {38,51,50,89,74,33,60,67,94}, // Bamdi Madbukele
        {49,91,65,57,84,45,67,93,53}, // Gay Flowers
        {38,57,59,88,72,31,55,77,92}, // Trey Hendickson
        {36,46,43,76,79,29,58,62,83}, // Ronnie Cumley
        {34,44,41,74,77,27,56,60,81}, // Ryan Azul
        {41,72,86,73,73,36,56,87,71}, // Kate Wigglins
    },
    { // Cincinnati Bagels
        {53,95,69,61,88,49,71,97,57}, // Da'Mar Chase
        {94,59,51,55,84,88,88,79,61}, // Joe Butole
        {40,53,52,91,76,35,62,69,96}, // Dexter Morgan III
        {51,93,67,59,86,47,69,95,55}, // TShirt Piggins
        {38,48,45,78,81,31,60,64,85}, // Amarius Whims
        {38,51,50,89,74,33,60,67,94}, // Josh Allen
        {38,57,59,88,72,31,55,77,92}, // Boy Many
        {43,74,88,75,75,38,58,89,73}, // DJ Turntable II
        {47,76,55,60,88,40,72,82,67}, // Chase Whites
        {45,83,60,67,82,37,70,82,70}, // Mike Guesski
    },
    { // Cleveland Blacks
        {49,80,94,81,81,44,64,95,79}, // Denzel Wart
        {47,74,81,95,81,39,66,86,94}, // Cartson Schwishinger
        {45,72,79,93,79,37,64,84,92}, // Sucky WIllicums
        {51,89,66,73,88,43,76,88,76}, // Harold Fanny Jr
        {40,59,61,90,74,33,57,79,94}, // Song Verse
        {45,76,86,86,78,39,59,89,85}, // Grant Midic
        {36,49,48,87,72,31,58,65,92}, // Mason Numbers
        {36,46,43,76,79,29,58,62,83}, // Elgton John
        {47,76,55,60,88,40,72,82,67}, // Quinshon Jerkins
        {86,51,43,47,76,80,80,71,53}, // Deshaun Cockson
    },
    { // Pittsburgh Schmeaters
        {44,63,65,94,78,37,61,83,98}, // DJ Cock
        {42,55,54,93,78,37,64,71,98}, // Cam Gayward
        {47,78,88,88,80,41,61,91,87}, // Bailin Banksey
        {40,50,47,80,83,33,62,66,87}, // Zach Hoffman
        {45,76,90,77,77,40,60,91,75}, // Jamel Bean
        {51,80,59,64,92,44,76,86,71}, // Jaylen Ballin
        {38,57,59,88,72,31,55,77,92}, // Alex Dicksmith
        {47,89,63,55,82,43,65,91,51}, // Donkey Kong Metcalf
        {34,44,41,74,77,27,56,60,81}, // Kenny McCumquick
        {86,51,43,47,76,80,80,71,53}, // Rednose Rudolph
    },
    { // Denver Potheads
        {42,52,49,82,85,35,64,68,89}, // Cum Meinerz
        {42,52,49,82,85,35,64,68,89}, // Garett Balls
        {47,78,92,79,79,42,62,93,77}, // Pat Curtain II
        {42,61,63,92,76,35,59,81,96}, // Dik Bonito
        {38,51,50,89,74,33,60,67,94}, // Zach Allen
        {45,76,86,86,78,39,59,89,85}, // Sukinona Hotanga
        {41,68,75,89,75,33,60,80,88}, // Alex Singlecom
        {43,74,84,84,76,37,57,87,83}, // Braydon Boned
        {36,55,57,86,70,29,53,75,90}, // Jonathon Pooper
        {86,51,43,47,76,80,80,71,53}, // Bo Dix
    },
    { // Kansas City Cherokee Chicksaw Chickataw Navajo
        {42,52,49,82,85,35,64,68,89}, // Creed Humpfree
        {55,84,63,68,96,48,80,90,75}, // Kenneth Runner
        {92,57,49,53,82,86,86,77,59}, // Patrick Star
        {40,50,47,80,83,33,62,66,87}, // Gay Smith
        {49,87,64,71,86,41,74,86,74}, // Travis Swift
        {38,51,50,89,74,33,60,67,94}, // Chris Boned
        {41,68,75,89,75,33,60,80,88}, // True Transquill
        {47,89,63,55,82,43,65,91,51}, // Jasmin Rice
        {36,55,57,86,70,29,53,75,90}, // George Suckopolis
        {41,72,86,73,73,36,56,87,71}, // Mansoor Wrestler
    },
    { // Las Vegas Rappers
        {53,91,68,75,90,45,78,90,78}, // Brock Boswer
        {44,63,65,94,78,37,61,83,98}, // Maxx Cocky
        {40,50,47,80,83,33,62,66,87}, // Kolton Cocksy
        {40,50,47,80,83,33,62,66,87}, // Tyler Lindercum
        {51,80,59,64,92,44,76,86,71}, // Ashton Meaty
        {45,76,86,86,78,39,59,89,85}, // Jeremy Linn
        {43,74,88,75,75,38,58,89,73}, // Bigol Johnson
        {47,85,62,69,84,39,72,84,72}, // Micheal Meyers III
        {39,66,73,87,73,31,58,78,86}, // Nokobe Cream
        {86,51,43,47,76,80,80,71,53}, // Retardo Mendoza
    },
    { // Los Angeles Richers
        {49,80,90,90,82,43,63,93,89}, // Dawin James Jr
        {42,52,49,82,85,35,64,68,89}, // Rashad Plater
        {40,50,47,80,83,33,62,66,87}, // Joe ALtaccount
        {42,61,63,92,76,35,59,81,96}, // Khalil Cack
        {45,76,86,86,78,39,59,89,85}, // Thomas Jefferson
        {51,80,59,64,92,44,76,86,71}, // O'Mario Hampton
        {47,89,63,55,82,43,65,91,51}, // Laid McCocky
        {41,68,75,89,75,33,60,80,88}, // Daiyan Penly
        {41,72,86,73,73,36,56,87,71}, // Dante Infernoson
        {86,51,43,47,76,80,80,71,53}, // Justin Squirther
    },
};
}
