# Superb Input Precision

Makes your clicks count at the moment you actually clicked, instead of at the start of the tick.

## How is it different from CBF and CBS?

There are two steps to this:

1. Work out **when** you clicked.
2. **Do something** with that info.

SIP, syzzi's Click Between Frames, and RobTop's Click Between Steps all do the first step in pretty much the same way. The second step is where they differ:

- **CBF and CBS** split the tick into smaller ones, which slightly changes the physics.
- **SIP** runs one normal tick, then corrects your position and velocity to match when you clicked.

This avoids the small position errors that splitting a tick can cause.

For the full explanation, see the [GitHub README](https://github.com/ch-zzzy/Superb-Input-Precision).

## Is it better than CBF?

That's subjective. SIP aims to stay close to vanilla physics, but CBF uses the same method as RobTop's own CBS, so one may argue that CBF is the more vanilla one.

## Is it cheating?

Input precision beyond what CBS offers isn't vanilla, and most likely never will be unless RobTop updates it again, so this mod may be considered cheating.

As of December 2026, it isn't allowed on Pointercrate, AREDL, or GDL. This may change, so check the rules of your list before using it for a completion.

When you beat a level, a small watermark in the top right of the end screen shows if SIP was used.

## Which settings should I use?

The defaults are fine. Input Refresh Rate only exists if you want to *limit* how precise your clicks are. It has nothing to do with the game's tick rate.

## Future plans

- Platformer keys support
- Botting support
- 2.1 mode (someday, maybe, i hope)

## Credits

- Thanks to syzzi for the original CBF idea, this was obviously heavily inspired by it. [CBF GitHub](https://github.com/theyareonit/Click-Between-Frames)

- Thanks to alex/sinc0s for logo inspo and permission

## Bugs/Questions

I'm not an expert modder or coder, so don't be surprised if you find any bugs. Please leave a [bug report](https://github.com/ch-zzzy/Superb-Input-Precision/issues/new?template=bug-report.yml) on the GitHub page if you have any issues.\
For questions, [ask here](https://github.com/ch-zzzy/Superb-Input-Precision/discussions/new?category=q-a) instead.
