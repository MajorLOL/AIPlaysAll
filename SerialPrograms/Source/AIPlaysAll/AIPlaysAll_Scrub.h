/*  AIPlaysAll Scrub
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Text that leaves the program for somewhere else (to Claude, to the
 *  clipboard to paste, to a file to share) is cleaned of what is private:
 *
 *    - the name of the Windows account in a path (C:\Users\<name>\...);
 *    - a Discord webhook address, a Discord bot token;
 *    - the topic of a phone (ntfy), and what comes after "/webhook/" in another
 *      address that gets the messages: who knows it can use it;
 *    - the key of an AI service (Claude, OpenAI, OpenRouter, Google...), a
 *      GitHub token, a token of a sign-in with ChatGPT and the like (a JWT);
 *    - the value after "token", "password", "secret", "api key" or
 *      "authorization" (and a "Bearer" token);
 *    - the Trainer ID and the Secret ID of a save, where the programs write
 *      them (FireRed and LeafGreen, Brilliant Diamond and Shining Pearl, XD,
 *      HOME);
 *    - the names of players of Pokemon GO, where the bot of the phone writes
 *      them (friends, the opponent and the account itself before a battle);
 *    - every key that the program itself keeps for the user, whatever its form.
 *
 *  It goes by the form of the text, not by where it came from: a line of a
 *  log that happens to hold one is cleaned like any other.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_Scrub_H
#define PokemonAutomation_AIPlaysAll_Scrub_H

#include <QString>

namespace PokemonAutomation{
namespace AIPlaysAll{


//  The text with what is private taken out, line by line; the rest as it was.
QString scrub_private_text(const QString& text);

//  A key that the program keeps for the user (Assistant_Settings.h,
//  SecretStore): taken out of every text from now on, also after the user
//  forgot it (it may be in the log). One of less than 8 characters is not: it
//  could be a word. From any thread.
void scrub_secret(const QString& secret);
//  For the tests: as in a program that has just started.
void forget_scrubbed_secrets();



}
}
#endif
