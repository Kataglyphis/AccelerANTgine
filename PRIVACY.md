<!-- Built from privacy.toml. Change that file, then run ANTfrastructure's privacy_facts.py --write. -->

# Privacy policy for AccelerANTgine

For the installed program, the C++ library and the Python package. Last changed: 2 January 2027. [Deutsch](PRIVACY.de.md)

**In short:** AccelerANTgine works on your own device. It has no account and no advertising, and it sends nothing to me. Pictures
leave the device only when you start a stream. One Microsoft component on Windows can
[report to Microsoft](#connections-to-other-companies).

Responsible: Jonas Heinle, [contact@jonasheinle.de](mailto:contact@jonasheinle.de)

## What it works with

| Data | What happens with it |
| --- | --- |
| Camera pictures, videos and photos | It looks for people, animals and things in them, on your device. It does not save them. |
| What it found | Shown, and written only to a file that you name. |
| A stream you start | The picture goes, encrypted, to everyone who opens the stream. They find each other through the signalling server you name; without one it is your own device. Anyone who reaches that server can watch. |
| Texts for a language model | The model runs on your device. Questions and answers are not saved. |
| A list of the media plugins (Linux) | Kept in `~/.cache/kataglyphis-gstreamer` for a faster start. It holds nothing about you. |

## Connections to other companies

### Microsoft

- When: On Windows, detection on the graphics card uses Microsoft's DirectML. Microsoft built a usage report into it.
- It receives: Technical data about its use, such as the graphics card and errors. Microsoft's licence says that you can turn off much of it, but not all. The Windows settings are under *Settings → Privacy & security → Diagnostics & feedback*. I do not receive it.
- [Its privacy policy](https://aka.ms/privacy)

### Google

- When: You start a stream with version 0.0.7 or older. Your device asks a Google server for its own public address. Newer versions ask no server unless you name one.
- It receives: The IP address. No pictures.
- [Its privacy policy](https://policies.google.com/privacy)

Each company handles this data under its own privacy policy.

## Deleting your data

Delete the files that you had it write. On Linux also delete `~/.cache/kataglyphis-gstreamer`.

## Your rights

I receive no data from it, so I have none that I could show, correct or delete. If you write to me,
I use your message only to answer you. For questions, or if you think something here is wrong,
write to the address above. You can also complain to a data protection authority.

## Changes

A new version of this page replaces this one. Its
[history](https://github.com/Kataglyphis/AccelerANTgine/commits/develop/PRIVACY.md) shows every change.
