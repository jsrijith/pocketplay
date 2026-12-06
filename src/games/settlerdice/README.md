# Settler Dice

Six resource dice for the CATAN Dice Game. PocketPlay rolls the dice and shows what they'll build. The building, the score and the board stay on paper.

## Screenshot

<img src="screenshot.png" alt="Settler Dice being played on PocketPlay" width="240">

Drawn on a PC by `tools/preview/screenshots.sh`, with the same pixels the panel shows.

## The dice

Each of the six dice shows one of six faces:

| Face | Drawn as |
|---|---|
| **Ore** | a rock |
| **Grain** | a wheat sheaf |
| **Wool** | a sheep |
| **Lumber** | three log ends |
| **Brick** | a stack of bricks |
| **Gold** | three gold bars |

## A turn

- `ROLL`, or the Down button, rolls the dice. You get up to three rolls a turn, and the capsule at the top says `ROLL 2 OF 3`.
- The first roll throws all six dice. After that, `ROLL` throws only the dice still in the tray, the row under the caption.
- To set a die aside, tap it in the tray and then tap a row of the table. It stays out of later rolls.
- To roll a set-aside die again, tap it in the table. It goes back to the tray.
- You can stop whenever you like. Once the third roll is in, the capsule turns black and `ROLL` dims.
- `NEW TURN` clears the dice for the next player.

## The table

The table has a row each for the **road**, **knight**, **settlement** and **city**. Each row shows what it costs as dimmed faces:

| Build | Cost |
|---|---|
| Road | brick, lumber |
| Knight | ore, wool, grain |
| Settlement | brick, lumber, wool, grain |
| City | 3 ore, 2 grain |

- A die only goes into a slot of its own face. If a row has no room for it, the caption says so (`NO ROOM FOR WOOL IN ROAD`), and the die stays picked so you can tap another row.
- When a build is whole, it gets a line under it and the row's icon turns black. The caption then lists what you can build, such as `BUILDS: 2 ROADS, 1 KNIGHT`.
- Once a road or knight is whole, its row opens space for another one, up to three roads or two knights.

## Gold

Gold builds nothing by itself. Once you've finished rolling, you can trade two gold for any one resource:

- Pick a gold die, then tap the row you want a resource for. If another gold die is in the tray, the picked die turns into the resource that row needs next, with a small coin on it.
- The second gold is spent, and is crossed out in the tray. One gold on its own can't be used (`A TRADE NEEDS 2 GOLD`).
- A trade ends your rolling. The capsule says `ROLLING DONE` and `ROLL` dims.
- Tapping a traded die in the table undoes the trade: both dice are gold again, and you can roll again if you have rolls left.

## Saves

`settlerdice` in `/.pocketplay/` holds the turn: the rolls taken, each die's face, and where each die is. It's written on every change, so sleep or a flat battery brings back the same turn. `NEW TURN` erases it.

## Credits

Made for playing the [CATAN Dice Game](https://www.catan.com/catan-dice-game). The dice faces and icons are PocketPlay's own drawings.
