// Roboto Flex 600 letter widths, in hundredths of the text size
const WD={};Object.entries({"0": "­", "21": "'", "24": " ", "25": "‘’", "26": "ijlìíîïĩīĭįıĵĺļľł", "28": "IÌÍÎÏĨĪĬĮİ", "29": "/\\", "30": ",|", "31": ".:;f¦·", "32": "!¡", "33": "tţŧ", "34": "-", "35": "[]rŕŗř", "36": "(){}²³¹", "37": "°", "41": "\"", "45": "ª", "46": "º", "47": "_", "48": "“”", "49": "vzźżž", "50": "`y¨¯´¸ýÿŀŷ–", "51": "x", "52": "?s¿śŝşš", "53": "+<=>k¢£¬±×÷ĳķ", "54": "$*c¥«»çćĉċč", "55": "Le~èéêëēĕėęěĸĹĻĽĿŁ", "56": "0123456789FJĴ", "57": "aàáâãäåðāăąť", "58": "ET^hnuÈÉÊËñùúûüĒĔĖĘĚĥħńņňŋŢŤŦũūŭůűų", "59": "bdgopqòóôõöøþďđĝğġģōŏő", "60": "Z¤µÞŹŻŽ", "61": "PSYÝŚŜŞŠŶŸ", "62": "X", "63": "R¶ŔŖŘ", "64": "BKVĶ", "65": "&A§ÀÁÂÃÄÅßĀĂĄ", "67": "CÇĆĈĊČ", "68": "DUÐÙÚÛÜĎĐŨŪŬŮŰŲ", "69": "GĜĞĠĢ", "71": "NŃŅŇŊ", "72": "HOQÑÒÓÔÕÖØĤĦŌŎŐ", "75": "¼", "77": "#½¾", "79": "wŵ", "83": "ŉ", "84": "Ĳ", "85": "©®", "88": "mæ", "90": "M", "92": "%…", "93": "WœŴ", "94": "ÆŒ", "99": "—", "106": "@"}).forEach(([w,s])=>[...s].forEach(c=>{WD[c]=w/100;}));
const IC={
bulb:'M12 2a7 7 0 0 0-7 7c0 2.38 1.19 4.47 3 5.74V17a1 1 0 0 0 1 1h6a1 1 0 0 0 1-1v-2.26c1.81-1.27 3-3.36 3-5.74a7 7 0 0 0-7-7M9 21a1 1 0 0 0 1 1h4a1 1 0 0 0 1-1v-1H9z',
ceiling:'M8 9h3V4h2v5h3l4 8H4zm6 9a2 2 0 0 1-2 2a2 2 0 0 1-2-2z',
shade:'M20 19V3H4v16H2v2h20v-2zM6 19v-6h5v1.8c-.4.3-.8.8-.8 1.4c0 1 .8 1.8 1.8 1.8s1.8-.8 1.8-1.8c0-.6-.3-1.1-.8-1.4V13h5v6z',
blinds:'M3 2h18a1 1 0 0 1 1 1v2a1 1 0 0 1-1 1h-1v7a1 1 0 0 1-1 1h-6v2.17c1.17.41 2 1.52 2 2.83a3 3 0 0 1-3 3a3 3 0 0 1-3-3c0-1.31.83-2.42 2-2.83V14H5a1 1 0 0 1-1-1V6H3a1 1 0 0 1-1-1V3a1 1 0 0 1 1-1m9 16a1 1 0 0 0-1 1a1 1 0 0 0 1 1a1 1 0 0 0 1-1a1 1 0 0 0-1-1',
thermo:'M15 13V5a3 3 0 0 0-6 0v8a5 5 0 1 0 6 0m-3-9a1 1 0 0 1 1 1v3h-2V5a1 1 0 0 1 1-1',
fire:'M17.66 11.2c-.23-.3-.51-.56-.77-.82c-.67-.6-1.43-1.03-2.07-1.66C13.33 7.26 13 4.85 13.95 3c-.95.23-1.78.75-2.49 1.32c-2.59 2.08-3.61 5.75-2.39 8.9c.04.1.08.2.08.33c0 .22-.15.42-.35.5c-.23.1-.47.04-.66-.12a.6.6 0 0 1-.14-.17c-1.13-1.43-1.31-3.48-.55-5.12C5.78 10 4.87 12.3 5 14.47c.06.5.12 1 .29 1.5c.14.6.41 1.2.71 1.73c1.08 1.73 2.95 2.97 4.96 3.22c2.14.27 4.43-.12 6.07-1.6c1.83-1.66 2.47-4.32 1.53-6.6l-.13-.26c-.21-.46-.77-1.26-.77-1.26m-3.16 6.3c-.28.24-.74.5-1.1.6c-1.12.4-2.24-.16-2.9-.82c1.19-.28 1.9-1.16 2.11-2.05c.17-.8-.15-1.46-.28-2.23c-.12-.74-.1-1.37.17-2.06c.19.38.39.76.63 1.06c.77 1 1.98 1.44 2.24 2.8c.04.14.06.28.06.43c.03.82-.33 1.72-.93 2.27',
snow:'m20.79 13.95l-2.33.62l-2-1.13v-2.88l2-1.13l2.33.62l.52-1.93l-1.77-.47l.46-1.77l-1.93-.52l-.62 2.33l-2 1.13L13 7.38V5.12l1.71-1.71L13.29 2L12 3.29L10.71 2L9.29 3.41L11 5.12v2.26L8.5 8.82l-2-1.13l-.58-2.33L4 5.88l.47 1.77l-1.77.47l.52 1.93l2.33-.62l2 1.13v2.89l-2 1.13l-2.33-.62l-.52 1.93l1.77.47L4 18.12l1.93.52l.62-2.33l2-1.13L11 16.62v2.26l-1.71 1.71L10.71 22L12 20.71L13.29 22l1.41-1.41l-1.7-1.71v-2.26l2.5-1.45l2 1.13l.62 2.33l1.88-.51l-.47-1.77l1.77-.47zM9.5 10.56L12 9.11l2.5 1.45v2.88L12 14.89l-2.5-1.45z',
power:'m16.56 5.44l-1.45 1.45A5.97 5.97 0 0 1 18 12a6 6 0 0 1-6 6a6 6 0 0 1-6-6c0-2.17 1.16-4.06 2.88-5.12L7.44 5.44A7.96 7.96 0 0 0 4 12a8 8 0 0 0 8 8a8 8 0 0 0 8-8c0-2.72-1.36-5.12-3.44-6.56M13 3h-2v10h2',
bright:'M12 18V6a6 6 0 0 1 6 6a6 6 0 0 1-6 6m8-2.69L23.31 12L20 8.69V4h-4.69L12 .69L8.69 4H4v4.69L.69 12L4 15.31V20h4.69L12 23.31L15.31 20H20z',
warm:'M15 13V5a3 3 0 0 0-6 0v8a5 5 0 1 0 6 0m-3-9a1 1 0 0 1 1 1v3h-2V5a1 1 0 0 1 1-1',
color:'M17.5 12a1.5 1.5 0 0 1-1.5-1.5A1.5 1.5 0 0 1 17.5 9a1.5 1.5 0 0 1 1.5 1.5a1.5 1.5 0 0 1-1.5 1.5m-3-4A1.5 1.5 0 0 1 13 6.5A1.5 1.5 0 0 1 14.5 5A1.5 1.5 0 0 1 16 6.5A1.5 1.5 0 0 1 14.5 8m-5 0A1.5 1.5 0 0 1 8 6.5A1.5 1.5 0 0 1 9.5 5A1.5 1.5 0 0 1 11 6.5A1.5 1.5 0 0 1 9.5 8m-3 4A1.5 1.5 0 0 1 5 10.5A1.5 1.5 0 0 1 6.5 9A1.5 1.5 0 0 1 8 10.5A1.5 1.5 0 0 1 6.5 12M12 3a9 9 0 0 0-9 9a9 9 0 0 0 9 9a1.5 1.5 0 0 0 1.5-1.5c0-.39-.15-.74-.39-1c-.23-.27-.38-.62-.38-1a1.5 1.5 0 0 1 1.5-1.5H16a5 5 0 0 0 5-5c0-4.42-4.03-8-9-8',
updown:'M17.45 17.55L12 23l-5.45-5.45l1.41-1.41L11 19.17V4.83L7.96 7.86L6.55 6.45L12 1l5.45 5.45l-1.41 1.41L13 4.83v14.34l3.04-3.03z',
tilt:'M20 19H4.09L14.18 4.43l1.64 1.14l-4.54 6.56c1.61.83 2.72 2.49 2.72 4.41c0 .16 0 .31-.03.46H20zM7.91 17h4.05c.04-.15.04-.3.04-.46c0-1.26-.76-2.32-1.86-2.76z',
auto:'m12.92 1.58l-1.74 1l1.21 2.09l-.59 2.18L9 7.6L7.38 6l.04-2.41H5.43v1.83H3.59l.01 2H6l1.65 1.61l-.75 2.79l-2.22.58l-2.09-1.2l-1 1.73l1.58.91l-.91 1.58l1.74 1l1.19-2.09l2.23-.58l.5.51l1.4-1.4l-.54-.54l.75-2.78l2.79-.76l.53.54l1.41-1.41l-.53-.54l.59-2.18L16.41 4l-1-1.75l-1.58.91zM20.72 4L4 20.72L5.27 22l4.89-4.89a4.99 4.99 0 0 0 7.67-2.82c.39-1.43.1-2.93-.72-4.13L22 5.27zm-1.98 5c.44.63.79 1.38 1.01 2.19s.28 1.62.21 2.42l2.69-3.2zm.58 6.95c-.32.72-.82 1.4-1.39 1.99c-.59.59-1.27 1.06-1.97 1.4l4.09.72zM9 18.71l1.41 3.95l3.18-2.71c-.78.05-1.59.02-2.4-.19c-.83-.22-1.57-.59-2.19-1.05',
stop:'M18 18H6V6h12z',
cog:'M12 15.5A3.5 3.5 0 0 1 8.5 12A3.5 3.5 0 0 1 12 8.5a3.5 3.5 0 0 1 3.5 3.5a3.5 3.5 0 0 1-3.5 3.5m7.43-2.53c.04-.32.07-.64.07-.97s-.03-.66-.07-1l2.11-1.63c.19-.15.24-.42.12-.64l-2-3.46c-.12-.22-.39-.31-.61-.22l-2.49 1c-.52-.39-1.06-.73-1.69-.98l-.37-2.65A.506.506 0 0 0 14 2h-4c-.25 0-.46.18-.5.42l-.37 2.65c-.63.25-1.17.59-1.69.98l-2.49-1c-.22-.09-.49 0-.61.22l-2 3.46c-.13.22-.07.49.12.64L4.57 11c-.04.34-.07.67-.07 1s.03.65.07.97l-2.11 1.66c-.19.15-.25.42-.12.64l2 3.46c.12.22.39.3.61.22l2.49-1.01c.52.4 1.06.74 1.69.99l.37 2.65c.04.24.25.42.5.42h4c.25 0 .46-.18.5-.42l.37-2.65c.63-.26 1.17-.59 1.69-.99l2.49 1.01c.22.08.49 0 .61-.22l2-3.46c.12-.22.07-.49-.12-.64z',
check:'M21 7L9 19l-5.5-5.5l1.41-1.41L9 16.17L19.59 5.59z',
wifi:'m12 21l3.6-4.8c-1-.75-2.25-1.2-3.6-1.2s-2.6.45-3.6 1.2zm0-18C7.95 3 4.21 4.34 1.2 6.6L3 9c2.5-1.88 5.62-3 9-3s6.5 1.12 9 3l1.8-2.4C19.79 4.34 16.05 3 12 3m0 6c-2.7 0-5.19.89-7.2 2.4l1.8 2.4C8.1 12.67 9.97 12 12 12s3.9.67 5.4 1.8l1.8-2.4C17.19 9.89 14.7 9 12 9',
restart:'M12 4c2.1 0 4.1.8 5.6 2.3c3.1 3.1 3.1 8.2 0 11.3c-1.8 1.9-4.3 2.6-6.7 2.3l.5-2c1.7.2 3.5-.4 4.8-1.7c2.3-2.3 2.3-6.1 0-8.5C15.1 6.6 13.5 6 12 6v4.6l-5-5l5-5zM6.3 17.6C3.7 15 3.3 11 5.1 7.9l1.5 1.5c-1.1 2.2-.7 5 1.2 6.8q.75.75 1.8 1.2l-.6 2q-1.5-.6-2.7-1.8',
timer:'M12 20a7 7 0 0 1-7-7a7 7 0 0 1 7-7a7 7 0 0 1 7 7a7 7 0 0 1-7 7m7.03-12.61l1.42-1.42c-.45-.51-.9-.97-1.41-1.41L17.62 6c-1.55-1.26-3.5-2-5.62-2a9 9 0 0 0-9 9a9 9 0 0 0 9 9c5 0 9-4.03 9-9c0-2.12-.74-4.07-1.97-5.61M11 14h2V8h-2m4-7H9v2h6z',
clock:'M12 20a8 8 0 0 0 8-8a8 8 0 0 0-8-8a8 8 0 0 0-8 8a8 8 0 0 0 8 8m0-18a10 10 0 0 1 10 10a10 10 0 0 1-10 10C6.47 22 2 17.5 2 12A10 10 0 0 1 12 2m.5 5v5.25l4.5 2.67l-.75 1.23L11 13V7z',
fan:'M12 11a1 1 0 0 0-1 1a1 1 0 0 0 1 1a1 1 0 0 0 1-1a1 1 0 0 0-1-1m.5-9c4.5 0 4.61 3.57 2.25 4.75c-.99.49-1.43 1.54-1.62 2.47c.48.2.9.51 1.22.91c3.7-2 7.68-1.21 7.68 2.37c0 4.5-3.57 4.6-4.75 2.23c-.5-.99-1.56-1.43-2.49-1.62c-.2.48-.51.89-.91 1.23c1.99 3.69 1.2 7.66-2.38 7.66c-4.5 0-4.59-3.58-2.23-4.76c.98-.49 1.42-1.53 1.62-2.45c-.49-.2-.92-.52-1.24-.92C5.96 15.85 2 15.07 2 11.5C2 7 5.56 6.89 6.74 9.26c.5.99 1.55 1.42 2.48 1.61c.19-.48.51-.9.92-1.22C8.15 5.96 8.94 2 12.5 2',
speaker:'M12 12a3 3 0 0 0-3 3a3 3 0 0 0 3 3a3 3 0 0 0 3-3a3 3 0 0 0-3-3m0 8a5 5 0 0 1-5-5a5 5 0 0 1 5-5a5 5 0 0 1 5 5a5 5 0 0 1-5 5m0-16a2 2 0 0 1 2 2a2 2 0 0 1-2 2a2 2 0 0 1-2-2c0-1.11.89-2 2-2m5-2H7c-1.11 0-2 .89-2 2v16a2 2 0 0 0 2 2h10a2 2 0 0 0 2-2V4a2 2 0 0 0-2-2',
play:'M8 5.14v14l11-7z',
pause:'M14 19h4V5h-4M6 19h4V5H6z',
star:'M12 17.27L18.18 21l-1.64-7.03L22 9.24l-7.19-.62L12 2L9.19 8.62L2 9.24l5.45 4.73L5.82 21z',
bulbs:'M15 14v2a1 1 0 0 1-1 1h-4a1 1 0 0 1-1-1v-2a5 5 0 1 1 6 0m-1 4h-4v1a1 1 0 0 0 1 1h2a1 1 0 0 0 1-1m-7 0v-1H5v1a1 1 0 0 0 1 1h1.17A2.9 2.9 0 0 1 7 19m-2-9a6.8 6.8 0 0 1 .68-3A4 4 0 0 0 4 14.45V16a1 1 0 0 0 1 1h2v-2.12A6.92 6.92 0 0 1 5 10m12 8v1a2.9 2.9 0 0 1-.17 1H18a1 1 0 0 0 1-1v-1m-.68-11a6.8 6.8 0 0 1 .68 3a6.92 6.92 0 0 1-2 4.88V17h2a1 1 0 0 0 1-1v-1.55A4 4 0 0 0 18.32 7',
movie:'m20.84 2.18l-3.93.78l2.74 3.54l1.97-.4zm-6.87 1.36L12 3.93l2.75 3.53l1.96-.39zm-4.9.96l-1.97.41l2.75 3.53l1.96-.39zm-4.91 1l-.98.19a2 2 0 0 0-1.57 2.35L2 10l4.9-.97zM2 10v10a2 2 0 0 0 2 2h16c1.11 0 2-.89 2-2V10z',
moon:'m17.75 4.09l-2.53 1.94l.91 3.06l-2.63-1.81l-2.63 1.81l.91-3.06l-2.53-1.94L12.44 4l1.06-3l1.06 3zm3.5 6.91l-1.64 1.25l.59 1.98l-1.7-1.17l-1.7 1.17l.59-1.98L15.75 11l2.06-.05L18.5 9l.69 1.95zm-2.28 4.95c.83-.08 1.72 1.1 1.19 1.85c-.32.45-.66.87-1.08 1.27C15.17 23 8.84 23 4.94 19.07c-3.91-3.9-3.91-10.24 0-14.14c.4-.4.82-.76 1.27-1.08c.75-.53 1.93.36 1.85 1.19c-.27 2.86.69 5.83 2.89 8.02a9.96 9.96 0 0 0 8.02 2.89m-1.64 2.02a12.08 12.08 0 0 1-7.8-3.47c-2.17-2.19-3.33-5-3.49-7.82c-2.81 3.14-2.7 7.96.31 10.98c3.02 3.01 7.84 3.12 10.98.31',
sofa:'M12.5 7c0-1.11.89-2 2-2H18c1.1 0 2 .9 2 2v2.16c-1.16.41-2 1.51-2 2.81V14h-5.5zM6 11.96V14h5.5V7c0-1.11-.89-2-2-2H6c-1.1 0-2 .9-2 2v2.15c1.16.41 2 1.52 2 2.81m14.66-1.93c-.98.16-1.66 1.09-1.66 2.09V15H5v-3a2 2 0 1 0-4 0v5c0 1.1.9 2 2 2v2h2v-2h14v2h2v-2c1.1 0 2-.9 2-2v-5c0-1.21-1.09-2.18-2.34-1.97',
sun:'m3.55 19.09l1.41 1.41l1.8-1.79l-1.42-1.42M12 6c-3.31 0-6 2.69-6 6s2.69 6 6 6s6-2.69 6-6c0-3.32-2.69-6-6-6m8 7h3v-2h-3m-2.76 7.71l1.8 1.79l1.41-1.41l-1.79-1.8M20.45 5l-1.41-1.4l-1.8 1.79l1.42 1.42M13 1h-2v3h2M6.76 5.39L4.96 3.6L3.55 5l1.79 1.81zM1 13h3v-2H1m12 9h-2v3h2',
pot:'M19 19c0 1.11-.89 2-2 2H7a2 2 0 0 1-2-2v-7H3v-2h18v2h-2M8 1.5a3.35 3.35 0 0 0 0 6.7h1.53c.39 0 .76.1 1.08.3h2.02c-.58-1.05-1.77-1.75-3.1-1.75H8c-1 0-1.85-.98-1.85-2S7 3 8 3m4.85-1c0 1-.85 1.85-1.85 1.85v1.5c1.92 0 3.5 1.35 3.89 3.15h1.53a5.54 5.54 0 0 0-3.07-4.12c.62-.61 1-1.45 1-2.38Z',
dinner:'M11 9H9V2H7v7H5V2H3v7c0 2.12 1.66 3.84 3.75 3.97V22h2.5v-9.03C11.34 12.84 13 11.12 13 9V2h-2zm5-3v8h2.5v8H21V2c-2.76 0-5 2.24-5 4',
glow:'M14 8.5a1.5 1.5 0 0 0-1.5 1.5a1.5 1.5 0 0 0 1.5 1.5a1.5 1.5 0 0 0 1.5-1.5A1.5 1.5 0 0 0 14 8.5m0 4a1.5 1.5 0 0 0-1.5 1.5a1.5 1.5 0 0 0 1.5 1.5a1.5 1.5 0 0 0 1.5-1.5a1.5 1.5 0 0 0-1.5-1.5M10 17a1 1 0 0 0-1 1a1 1 0 0 0 1 1a1 1 0 0 0 1-1a1 1 0 0 0-1-1m0-8.5A1.5 1.5 0 0 0 8.5 10a1.5 1.5 0 0 0 1.5 1.5a1.5 1.5 0 0 0 1.5-1.5A1.5 1.5 0 0 0 10 8.5m4 12a.5.5 0 0 0-.5.5a.5.5 0 0 0 .5.5a.5.5 0 0 0 .5-.5a.5.5 0 0 0-.5-.5m0-3.5a1 1 0 0 0-1 1a1 1 0 0 0 1 1a1 1 0 0 0 1-1a1 1 0 0 0-1-1m7-3.5a.5.5 0 0 0-.5.5a.5.5 0 0 0 .5.5a.5.5 0 0 0 .5-.5a.5.5 0 0 0-.5-.5M18 5a1 1 0 0 0-1 1a1 1 0 0 0 1 1a1 1 0 0 0 1-1a1 1 0 0 0-1-1m0 4a1 1 0 0 0-1 1a1 1 0 0 0 1 1a1 1 0 0 0 1-1a1 1 0 0 0-1-1m0 8a1 1 0 0 0-1 1a1 1 0 0 0 1 1a1 1 0 0 0 1-1a1 1 0 0 0-1-1m0-4a1 1 0 0 0-1 1a1 1 0 0 0 1 1a1 1 0 0 0 1-1a1 1 0 0 0-1-1m-8-.5A1.5 1.5 0 0 0 8.5 14a1.5 1.5 0 0 0 1.5 1.5a1.5 1.5 0 0 0 1.5-1.5a1.5 1.5 0 0 0-1.5-1.5M10 7a1 1 0 0 0 1-1a1 1 0 0 0-1-1a1 1 0 0 0-1 1a1 1 0 0 0 1 1m0-3.5a.5.5 0 0 0 .5-.5a.5.5 0 0 0-.5-.5a.5.5 0 0 0-.5.5a.5.5 0 0 0 .5.5m0 17a.5.5 0 0 0-.5.5a.5.5 0 0 0 .5.5a.5.5 0 0 0 .5-.5a.5.5 0 0 0-.5-.5m-7-7a.5.5 0 0 0-.5.5a.5.5 0 0 0 .5.5a.5.5 0 0 0 .5-.5a.5.5 0 0 0-.5-.5m11-10a.5.5 0 0 0 .5-.5a.5.5 0 0 0-.5-.5a.5.5 0 0 0-.5.5a.5.5 0 0 0 .5.5M14 7a1 1 0 0 0 1-1a1 1 0 0 0-1-1a1 1 0 0 0-1 1a1 1 0 0 0 1 1m7 3.5a.5.5 0 0 0 .5-.5a.5.5 0 0 0-.5-.5a.5.5 0 0 0-.5.5a.5.5 0 0 0 .5.5M6 5a1 1 0 0 0-1 1a1 1 0 0 0 1 1a1 1 0 0 0 1-1a1 1 0 0 0-1-1M3 9.5a.5.5 0 0 0-.5.5a.5.5 0 0 0 .5.5a.5.5 0 0 0 .5-.5a.5.5 0 0 0-.5-.5M6 9a1 1 0 0 0-1 1a1 1 0 0 0 1 1a1 1 0 0 0 1-1a1 1 0 0 0-1-1m0 8a1 1 0 0 0-1 1a1 1 0 0 0 1 1a1 1 0 0 0 1-1a1 1 0 0 0-1-1m0-4a1 1 0 0 0-1 1a1 1 0 0 0 1 1a1 1 0 0 0 1-1a1 1 0 0 0-1-1',
wake:'M13.5 8H12v5l4.28 2.54l.72-1.21l-3.5-2.08zM13 3a9 9 0 0 0-9 9H1l3.96 4.03L9 12H6a7 7 0 0 1 7-7a7 7 0 0 1 7 7a7 7 0 0 1-7 7c-1.93 0-3.68-.79-4.94-2.06l-1.42 1.42A8.9 8.9 0 0 0 13 21a9 9 0 0 0 9-9a9 9 0 0 0-9-9',
tv:'M21 17H3V5h18m0-2H3a2 2 0 0 0-2 2v12a2 2 0 0 0 2 2h5v2h8v-2h5a2 2 0 0 0 2-2V5a2 2 0 0 0-2-2',
shape:'M11 13.5v8H3v-8zM12 2l5.5 9h-11zm5.5 11c2.5 0 4.5 2 4.5 4.5S20 22 17.5 22S13 20 13 17.5s2-4.5 4.5-4.5',
ha:'M21.8 13H20v8h-7v-3.33l2.79-2.79l.71.12a2.1 2.1 0 1 0 0-4.2a2.1 2.1 0 0 0-2.1 2.1l.1.71l-1.5 1.52V9.65c.66-.36 1.1-1.05 1.1-1.85A2.1 2.1 0 0 0 12 5.7a2.1 2.1 0 0 0-2.1 2.1c0 .8.44 1.49 1.1 1.85v5.48l-1.5-1.52l.1-.71a2.1 2.1 0 0 0-2.1-2.1a2.1 2.1 0 0 0-2.1 2.1A2.1 2.1 0 0 0 7.5 15l.71-.12L11 17.67V21H4v-8H2.25c-.42 0-.83 0-.83-.21c.01-.22.43-.64.86-1.07L11 3c.33-.33.67-.67 1-.67s.67.34 1 .67l4 4V6h2v3l2.78 2.78c.4.4.81.81.82 1.02c0 .2-.4.2-.8.2M7.5 12a.9.9 0 0 1 .9.9a.9.9 0 0 1-.9.9a.9.9 0 0 1-.9-.9a.9.9 0 0 1 .9-.9m9 0c.5 0 .9.4.9.9s-.4.9-.9.9a.9.9 0 0 1-.9-.9a.9.9 0 0 1 .9-.9M12 6.9c.5 0 .9.4.9.9s-.4.9-.9.9s-.9-.4-.9-.9s.4-.9.9-.9',
nowifi:'M2.28 3L1 4.27l1.47 1.47c-.43.26-.86.55-1.27.86L3 9c.53-.4 1.08-.75 1.66-1.07l2.23 2.23c-.74.34-1.45.75-2.09 1.24l1.8 2.4c.78-.58 1.66-1.03 2.6-1.33L11.75 15c-1.25.07-2.41.5-3.35 1.2L12 21l2.46-3.27L17.74 21L19 19.72M12 3c-2.15 0-4.2.38-6.1 1.07l2.39 2.4C9.5 6.16 10.72 6 12 6c3.38 0 6.5 1.11 9 3l1.8-2.4C19.79 4.34 16.06 3 12 3m0 6c-.38 0-.75 0-1.12.05l3.19 3.2c1.22.28 2.36.82 3.33 1.55l1.8-2.4C17.2 9.89 14.7 9 12 9'};
// Havelo dark tokens. hi = foreground role, box = container role, rail = empty track.
const PAL={
amber:{hi:'#ffe082',on:'#2b2100',box:'#5c4d21',mid:'#706036',rail:'#3a3219'},
blue:{hi:'#c2e7ff',on:'#13245e',box:'#424f63',mid:'#5c6d82',rail:'#30353d'},
heat:{hi:'#ffb59b',on:'#3a1b0d',box:'#5d4035',mid:'#7d5647',rail:'#282a2c'},
cool:{hi:'#9ccaff',on:'#13245e',box:'#424f63',mid:'#5c6d82',rail:'#282a2c'},
prim:{hi:'#a8c7fa',on:'#041e49',box:'#3e4759',mid:'#5c6d82',rail:'#30353d'},
off:{hi:'#9aa0a6',on:'#131314',box:'#37393b',mid:'#37393b',rail:'#282a2c'}};
const INK='#e3e3e3',MUTE='#9aa0a6',ERR='#f2b8b5',A0=-138,A1=138,RAD=Math.PI/180;
const clamp=(v,a,b)=>Math.max(a,Math.min(b,v)),n1=v=>+v.toFixed(1);
const pt=(r,a)=>{const t=(a-90)*RAD;return n1(120+r*Math.cos(t))+' '+n1(120+r*Math.sin(t));};
function seg(a0,a1,ri,ro,c0,c1){
  if((a1-a0)*RAD*ri<c0+c1+.5){c0=c1=Math.max(0,((a1-a0)*RAD*ri-.5)/2);if(a1-a0<.4)return'';}
  const o=(c,r)=>c/r/RAD,big=a1-a0>181?1:0;
  return `M${pt(ro,a0+o(c0,ro))}A${ro} ${ro} 0 ${big} 1 ${pt(ro,a1-o(c1,ro))}A${n1(c1)} ${n1(c1)} 0 0 1 ${pt(ro-c1,a1)}L${pt(ri+c1,a1)}A${n1(c1)} ${n1(c1)} 0 0 1 ${pt(ri,a1-o(c1,ri))}A${ri} ${ri} 0 ${big} 0 ${pt(ri,a0+o(c0,ri))}A${n1(c0)} ${n1(c0)} 0 0 1 ${pt(ri+c0,a0)}L${pt(ro-c0,a0)}A${n1(c0)} ${n1(c0)} 0 0 1 ${pt(ro,a0+o(c0,ro))}Z`;
}
const dot=(x,y,r)=>`M${n1(x-r)} ${n1(y)}a${r} ${r} 0 1 0 ${2*r} 0a${r} ${r} 0 1 0 ${-2*r} 0Z`;
const box=(x,y,w,h,r)=>`M${n1(x+r)} ${n1(y)}h${n1(w-2*r)}a${r} ${r} 0 0 1 ${r} ${r}v${n1(h-2*r)}a${r} ${r} 0 0 1 ${-r} ${r}h${n1(2*r-w)}a${r} ${r} 0 0 1 ${-r} ${-r}v${n1(2*r-h)}a${r} ${r} 0 0 1 ${r} ${-r}Z`;
function blob(R,lobes,amp,rot,cy){cy=cy||120;const b=R/(1+amp),p=[];for(let i=0;i<180;i++){const t=i*2*RAD,r=b*(1+amp*Math.cos(lobes*t));p.push(n1(120+r*Math.cos(t+rot*RAD))+' '+n1(cy+r*Math.sin(t+rot*RAD)));}return'M'+p.join('L')+'Z';}
function squircle(R,cy,cut){const p=[];for(let i=0;i<180;i++){const t=i*2*RAD,c=Math.abs(Math.cos(t)),s=Math.abs(Math.sin(t)),r=R/Math.pow(c**4.5+s**4.5,1/4.5);p.push(n1(120+r*Math.cos(t))+' '+n1(Math.min(cy+r*Math.sin(t),cut||240)));}return'M'+p.join('L')+'Z';}
const KSTOP=[[1500,255,137,4],[2700,255,184,106],[4000,255,237,212],[5000,255,255,255],[6500,203,227,255],[9000,142,197,255]];
const kelvin=k=>{let i=0;while(i<4&&k>KSTOP[i+1][0])i++;const a=KSTOP[i],b=KSTOP[i+1],t=clamp((k-a[0])/(b[0]-a[0]),0,1);return`rgb(${[1,2,3].map(j=>Math.round(a[j]+(b[j]-a[j])*t)).join(',')})`;};
const mix=(a,b,t)=>{const h=(c,i)=>parseInt(c.slice(i,i+2),16);return'#'+[1,3,5].map(i=>Math.round(h(a,i)+(h(b,i)-h(a,i))*t).toString(16).padStart(2,'0')).join('');};
const hue=h=>`hsl(${Math.round(h)},85%,66%)`;
const CTL={
light:c=>c.on===false?[]:[{id:'level',ic:'bright',label:'Brightness'}].concat(c.warm!=null?[{id:'warm',ic:'warm',label:'Warmth'}]:[],c.color!=null?[{id:'color',ic:'color',label:'Color'}]:[]),
shade:c=>c.tilt!=null?[{id:'level',ic:'updown',label:'Position'},{id:'tilt',ic:'tilt',label:'Tilt'}]:[],
setting:()=>[],speaker:()=>[],fan:()=>[],scenes:()=>[],
climate:c=>c.mode==='auto'&&c.on!==false?[{id:'low',ic:'fire',label:'Heat to'},{id:'high',ic:'snow',label:'Cool to'},{id:'mode',ic:'auto',label:'Mode'}]:[{id:'temp',ic:'thermo',label:'Target'},{id:'mode',ic:c.on===false?'power':c.mode==='cool'?'snow':'fire',label:'Mode'}]};
const MODES=[['heat','Heat','fire','heat'],['cool','Cool','snow','cool'],['auto','Heat and cool','auto','heat'],['off','Off','power','off']];
const LOOKS=[['ring','Ring'],['fill','Fill'],['shape','Shape']];
const RESTS=[[15,'15 seconds'],[30,'30 seconds'],[60,'1 minute'],[300,'5 minutes'],[0,'Never']];
const CLOCKS=[[12,'12-hour'],[24,'24-hour']];
const timeText=(d,h24)=>(h24?String(d.getHours()).padStart(2,'0'):String((d.getHours()+11)%12+1))+':'+String(d.getMinutes()).padStart(2,'0');
const wide=(x,z)=>[...x||''].reduce((a,c)=>a+(WD[c]||.6),0)*z;
const cut=(x,px,z)=>{x=x||'';if(wide(x,z)<=px)return x;while(x&&wide(x+'…',z)>px)x=x.slice(0,-1);return x.trimEnd()+'…';};
// a long name on two lines, broken between words, at the largest size that fits both
const two=(x,p1,p2,...sizes)=>{let L;for(const z of sizes){const w=x.split(' ');let a=w.shift();while(w.length&&wide(a+' '+w[0],z)<=p1)a+=' '+w.shift();const b=w.join(' ');L=[cut(a,p1,z),cut(b,p2,z),z];if(wide(a,z)<=p1&&wide(b,z)<=p2)break;}return L;};
const size=(x,px,...z)=>z.find(q=>wide(x,q)<=px)||z[z.length-1];
const tmin=d=>d.min!=null?d.min:50,tmax=d=>d.max!=null?d.max:90,deg=(d,v)=>(d.step||1)<1?(Math.round(v/d.step)*d.step).toFixed(1):''+Math.round(v);
const NAME={light:'bulb',shade:'shade',climate:'thermo',fan:'fan',speaker:'speaker'};
const GLOWS=[[0,'Off'],[.55,'Soft'],[1,'Bright']];
const WAKES=[['last','Last used'],['fav','Favorites']];
// knob speed: ms per click → how many steps that click is worth. A full turn is 24 clicks.
const quick=ms=>ms>=140?1:clamp(Math.round(Math.pow(140/Math.max(ms,8),1.3)),1,6);
// the five built-in lights: what is on screen, dark when it is off or idle → [colour, strength]
function glowOf(d){const L=d.level/100;
  if(d.type==='light')return[d.cm==='color'?hue(d.group?d.gcolor:d.color):d.warm!=null?kelvin(d.warm):'#ffd27a',d.on?.3+.7*L:0];
  if(d.type==='climate'){const heat=d.on!==false&&(d.mode==='heat'?d.temp>d.now:d.mode==='auto'&&d.low>d.now),cool=d.on!==false&&(d.mode==='cool'?d.temp<d.now:d.mode==='auto'&&d.high<d.now);return[cool?'#5aa9ff':'#ff8a50',heat||cool?.85:0];}
  if(d.type==='shade')return['#8fcfff',d.moving?.6:0];
  if(d.type==='fan')return['#8fcfff',d.on?.25+.6*L:0];
  if(d.type==='speaker')return['#7fa8ff',d.playing?.25+.7*L:0];
  return['#a8c7fa',0];}

// one line for a device in its room's list
function devRow(d){const off=d.dead||d.on===false,on=!off;
  if(d.type==='scenes')return{t:'Scenes',u:d.list.length+(d.list.length>1?' scenes':' scene'),ic:'color',pal:'prim'};
  const u=d.dead?'Unavailable':d.type==='climate'?deg(d,d.now)+'° now':d.type==='shade'?(d.level<=0?'Closed':d.level>=100?'Open':Math.round(d.level)+'% open'):off?'Off':d.type==='speaker'?(d.playing?'Playing':d.idle?'Idle':'Paused'):d.group&&d.k<d.n?d.k+' of '+d.n+' on':Math.round(d.level)+'%';
  return{t:d.name,u,ic:d.group&&d.type==='light'?'bulbs':d.tv?'tv':NAME[d.type],pal:d.dead?'off':d.type==='light'?(on?'amber':'off'):d.type==='climate'?(off?'off':d.mode==='cool'?'cool':'heat'):d.type==='speaker'?(d.playing?'prim':'off'):d.type==='shade'?'blue':on?'blue':'off'};}
/* s: {look, devs, i, ctl, v (shown value), rot, screen, note, noteBad, dead} → drawing lists */
function dial(s){
  const p=[],t=[],c=[],arcs=[],tx=[],k=s.look||'ring',d=s.devs[s.i],ctls=CTL[d.type](d),ct=(!s.dead&&ctls[s.ctl])||{id:d.type==='climate'?'temp':'level',label:''};
  let clip='',zones={top:true,mid:true,low:ctls.length>1};
  const path=(dd,f,o)=>{if(dd)p.push({d:dd,f,o:o==null?1:o});};
  const icon=(n,x,y,z,f,L,o)=>(L||p).push({d:IC[n],f,o:o==null?1:+o.toFixed(2),m:`translate(${n1(x-z/2)} ${n1(y-z/2)}) scale(${n1(z/24*100)/100})`});
  const text=(str,x,y,z,f,w,wd,u,L)=>(L||t).push({t:str,u:u||'',us:n1(z*.42),x:n1(x),y:n1(y),z,f,fv:`'wght' ${Math.round(w||500)},'wdth' ${Math.round(wd||100)}`});
  const done=()=>({p,t,c,tx,arcs,clip,zones});
  const D=s.dots||(d&&!s.confirm?{n:s.devs.length,i:s.i}:{n:0});const pager=()=>{const N=D.n;if(N<2)return;const g=9,M=Math.min(N,7),a=clamp(D.i-3,0,N-M),w0=(M-1)*g+12;let x=120-w0/2;for(let i=a;i<a+M;i++){const on=i===D.i,r=(i===a&&a>0)||(i===a+M-1&&a+M<N)?1.5:2.5;path(on?box(x,226.5,12,5,2.5):dot(x+2.5,229,r),on?INK:'#5f6368');x+=on?g+7:g;}};

  const okPill=()=>{path(box(86,178,68,42,21),'#a8c7fa');icon('check',120,199,24,'#041e49');zones.low=true;};
  if(s.screen==='wait'){path(blob(34,7,.14,s.rot||0),'#a8c7fa');text(s.label||'Reconnecting',120,182,17,INK,500);return done();}
  if(s.screen==='idle'){const lv=d.on===false||d.playing===false?0:d.level||0;if(lv>2)path(seg(A0,A0+(A1-A0)*lv/100,110,115,2.5,2.5),tone(d).mid);text(s.time||'9:30',120,138,62,INK,300,100);return done();}
  if(s.screen==='list'){ // the middle row is large; rows ease between sizes as the list moves
    const op=s.open==null?1:s.open,K=[[-3,-44,40,120],[-2,6,40,120],[-1,56,44,166],[0,120,68,212],[1,184,44,166],[2,234,40,120],[3,284,40,120]],at=s.v==null?s.li:s.v;
    if(s.title&&at<1.5){const y=62-at*66;tx.push({t:cut(s.title,150,17),x:n1(120-Math.min(150,wide(s.title,17))/2),y:n1(120+(y-120)*(.6+.4*clamp(op,0,1.2))),z:17,f:INK,o:+(clamp(op*1.5-.4,0,1)*clamp(1-at*.9,0,1)).toFixed(2),fv:"'wght' 600"});}
    s.items.forEach((e,j)=>{const k=j-at;if(Math.abs(k)>=2.9)return;const m=Math.floor(k)+3,u=k-Math.floor(k),A=K[m],B=K[Math.min(m+1,6)],L=q=>A[q]+(B[q]-A[q])*u,cy=L(1),h=L(2),w=L(3),near=clamp(1-Math.abs(k),0,1),on=Math.abs(k)<.5,Q=PAL[e.pal]||PAL.off,hi=e.pal==='off'?'#c4c7c5':Q.hi;
      const fan=clamp(op,0,1.2),y=120+(cy-120)*(.6+.4*fan),al=clamp(op*1.5-Math.abs(k)*.25*(1-clamp(op,0,1)),0,1),ease=near*near*(3-2*near);
      path(box(120-w/2,y-h/2,w,h,n1(h/2-8*near)),mix('#1e1f20',Q.box,ease),al);icon(e.ic,120-w/2+27+3*near,y,20+6*near,mix(MUTE,hi,ease),null,al);
      const x=n1(120-w/2+46+8*near),sub=e.u?clamp((near-.5)*2,0,1):0;
      const zs=size(e.t,w-62,18,17,16),z=15+(zs-15)*near,long=near>.6&&wide(e.t,16)>150;
      if(long){const L=two(e.t,146,146,15,14),o=+(al*clamp((near-.6)*4,0,1)).toFixed(2);[0,1].forEach(q=>tx.push({t:L[q],x,y:n1(y-4+18*q),z:L[2],f:'#ffffff',o,fv:"'wght' 600"}));return;}
      tx.push({t:cut(e.t,w-(on?62:58),z),x,y:n1(y+5-8*sub),z:n1(z),f:mix(INK,'#ffffff',ease),o:al,fv:`'wght' ${Math.round(500+100*near)}`});
      if(sub>.02)tx.push({t:cut(e.u,150,14),x,y:n1(y+17),z:15,f:hi,o:n1(sub*al*10)/10,fv:"'wght' 450"});});
    const N=s.items.length,sp=Math.min(60,N*12),a0=90-sp/2,a=a0+sp*clamp(at,0,N-1)/N;path(seg(a0,a0+sp,113,117,2,2),'#37393b');path(seg(a,a+sp/N,113,117,2,2),INK);return done();
  }
  if(s.screen==='link'){[['wifi','Wi-Fi',60],['ha','Home Assistant',116]].forEach(e=>{path(box(24,e[2],192,52,26),'#1e1f20');icon(e[0],50,e[2]+26,24,'#a8c7fa');
      tx.push({t:e[1],x:74,y:e[2]+23,z:16,f:INK,fv:"'wght' 600"},{t:'Connected',x:74,y:e[2]+41,z:15,f:'#a8c7fa',fv:"'wght' 450"});});okPill();return done();}
  if(s.screen==='pick'){picker(s.opts,s.v==null?s.n:s.v);okPill();return done();}
  let q=s.dead?PAL.off:tone(d,ct.id),off=s.dead||d.on===false,v=s.v,moving=d.moving&&ct.id==='level',nv=s.n==null?v:s.n;
  if(ct.id==='mode'){picker(MODES,s.v==null?nv:s.v);okPill();return done();}
  if(d.type==='scenes'){
    if(k==='shape')arcs.push({r:cut(d.room,140,15)+'\u00a0\u00a0',t:'Scenes',f:INK});else{{const rz=size(d.room,100,14,13,12);text(cut(d.room,100,rz),120,53,rz,MUTE,500);}text('Scenes',120,73,16,INK,600);}
    const at=s.v==null?nv:s.v,N=d.list.length;picker(d.list.map(e=>[e.name,cut(e.name,124,18),e.ic||'color','prim']),at,true);
    path(box(86,178,68,42,s.ran?15:21),'#a8c7fa');icon(s.ran?'check':'play',120,199,24,'#041e49');zones.low=true;
    if(N>1){const sp=Math.min(60,N*12),a0=90-sp/2,a=a0+sp*clamp(at,0,N-1)/N;path(seg(a0,a0+sp,113,117,2,2),'#37393b');path(seg(a,a+sp/N,113,117,2,2),INK);}
    pager();return done();}
  function picker(opts,at,head){const op=s.open==null?1:s.open,ink=e=>e[3]==='off'?INK:(PAL[e[3]]||PAL.prim).hi,bx=e=>(PAL[e[3]]||PAL.prim).box,N=opts.length-1,c0=clamp(at,0,N),lo=Math.floor(c0),hi=Math.min(lo+1,N),u=c0-lo;
    const z1=e=>e[1].length>11?18:e[1].length>6?22:26,wd=e=>Math.max(148,e[1].length*z1(e)*.53+(e[2]?36:0)+44),W=wd(opts[lo])+(wd(opts[hi])-wd(opts[lo]))*u,PW=W*(.7+.3*clamp(op,0,1.1));
    path(box(120-PW/2,82,PW,62,31),mix(bx(opts[lo]),bx(opts[hi]),u),clamp(op*2,0,1));
    const Y=[[-3,18],[-2,38],[-1,65],[0,113],[1,163],[2,186],[3,200]];
    opts.forEach((e,j)=>{const k=j-at;if(Math.abs(k)>=2.9)return;const m=Math.floor(k)+3,f=k-Math.floor(k),y0=Y[m][1]+(Y[Math.min(m+1,6)][1]-Y[m][1])*f,near=clamp(1-Math.abs(k),0,1),z=(k<-1?17+3*(k+1):17)+(z1(e)-17)*near;
      const al=clamp((k>1?1-(k-1)*2.5:k<-2?3+k:1)*clamp(op*1.6-.3*Math.abs(k),0,1),0,1)*(head&&k<0?clamp(1+k*2.5,0,1):1);if(al<.03)return;
      const y=113+(y0-113)*(.6+.4*clamp(op,0,1.2)),ico=e[2]?36*near:0,w=e[1].length*z*.53;
      if(e[2]&&near>.65)icon(e[2],120-(w+ico)/2+14,y,28*near,ink(e),null,clamp((near-.65)*3.5,0,1)*al);
      t.push({t:e[1],u:'',us:0,x:n1(120+ico/2),y:n1(y+z*.35),z:n1(z),f:mix(MUTE,ink(e),near),o:+al.toFixed(2),fv:`'wght' ${Math.round(500+100*near)}`});});}
  /* value → fraction, big text */
  const lamp=/light|fan|speaker/.test(d.type);let f=0,big='',unit='',wt=640,wd=104;
  if(ct.id==='warm'){f=(v-2000)/4500;big=''+Math.round(nv/50)*50;unit='K';}
  else if(ct.id==='color'){f=v/360;}
  else if(d.type==='climate'){f=(v-tmin(d))/(tmax(d)-tmin(d));big=deg(d,nv);unit='°';wd=112;}
  else{f=v/100;big=''+Math.round(nv);unit='%';if(lamp){wt=380+420*f;wd=82+44*f;}}
  f=clamp(f,0,1);
  const fA=a=>A0+(A1-A0)*clamp(a,0,1);
  if(off){big=s.dead?'':'Off';unit='';wt=500;wd=100;}
  if(d.type==='shade'&&ct.id==='level'&&!d.moving&&!s.dead){if(nv<=0){big='Closed';unit='';}if(nv>=100){big='Open';unit='';}}
  function L2(){return nv>0&&nv<100?'Open':'';}
  const real=moving?d.pos/100:f;
  let note=s.note!=null?s.note:s.dead?'Unavailable':moving?(nv>d.pos?'Opening':'Closing'):d.type==='climate'?deg(d,d.now)+'° now':off?'':d.type==='shade'?(ct.id==='tilt'?'Tilt':L2()):d.type==='speaker'?(k==='shape'?'':d.playing?cut(d.title,k==='fill'?180:150,15):d.idle?'Idle':'Paused'):d.group&&ct.id==='level'?(d.k<d.n?d.k+' of '+d.n+' on':d.n+' lights on'):ctls.length>1?ct.label:'';
  const L=big.length,sz=L>5?(k==='shape'?34:40):L>3?(k==='shape'?42:k==='ring'?48:52):L>2&&big!=='Off'?(k==='fill'?70:56):k==='fill'?84:k==='shape'?60:70;
  if(L===3&&big!=='Off')wd=Math.min(wd,108);

  const play=d.type==='speaker'&&!off,lowOn=(ctls.length>1||moving||s.confirm||play)&&!s.dead;
  function controls(ink,bg,sel,selInk){
    if(s.confirm){okPill();return;}
    if(moving){const w=68;path(box(120-w/2,178,w,42,15),INK);icon('stop',120,199,24,'#131314');zones.low=true;return;}
    if(play){path(box(86,178,68,42,d.playing?15:21),k==='fill'?'#131314':'#a8c7fa');icon(d.playing?'pause':'play',120,199,24,k==='fill'?'#a8c7fa':'#041e49');zones.low=true;return;}
    if(ctls.length<2||s.dead)return;
    const w=ctls.length*36+6;path(box(120-w/2,178,w,42,21),bg||'#1e1f20');
    ctls.forEach((e,i)=>{const x=120-w/2+3+36*i+18,on=i===s.ctl;if(on)path(box(x-18,181,36,36,18),sel||q.box);icon(e.ic,x,199,20,on?(selInk||q.hi):(ink||MUTE));});
  }

  if(k==='ring'){
    const ri=95,ro=115,g=4.8,hd=a=>seg(a-1.45,a+1.45,88,118,2.5,2.5);
    if(ct.id==='warm'||ct.id==='color'){
      const a=fA(f),N=130,cuts=[A0,A0+7];for(let i=1;i<=N;i++)cuts.push(A0+7+(A1-A0-14)*i/N);cuts.push(A1);
      const col=m=>ct.id==='warm'?kelvin(2000+4500*m):hue(360*m);
      for(let i=0;i<cuts.length-1;i++){const x0=cuts[i],x1=cuts[i+1],last=i===cuts.length-2,e=last?0:.5,fill=col(((x0+x1)/2-A0)/(A1-A0)),c0=i?0:10,c1=last?10:0;
        if(x1<=a-g||x0>=a+g)path(seg(x0,x1+(x1+e>a-g&&x0<a?0:e),ri,ro,c0,c1),fill);
        else{if(x0<a-g)path(seg(x0,a-g,ri,ro,c0,0),fill);if(x1>a+g)path(seg(a+g,x1+e,ri,ro,0,c1),fill);}}
      path(hd(a),'#fff');
      if(ct.id==='color')path(s.noteBad?blob(31,9,.07,f*360,115):blob(38,9,.07,f*360,124),hue(v));
    }else if(d.type==='climate'){
      const T=x=>(x-tmin(d))/(tmax(d)-tmin(d)),ca=fA(T(d.now));
      if(ct.id==='low'||ct.id==='high'){
        const lo=ct.id==='low'?f:T(d.low),hi=ct.id==='high'?f:T(d.high),la=fA(lo),ha=fA(hi);
        path(seg(A0,la-g,ri,ro,10,3),'#ffb59b',ct.id==='low'?1:.55);path(seg(la+g,ha-g,ri,ro,3,3),PAL.off.rail);path(seg(ha+g,A1,ri,ro,3,10),'#9ccaff',ct.id==='high'?1:.55);
        path(hd(la),ct.id==='low'?'#fff':'#ffb59b');path(hd(ha),ct.id==='high'?'#fff':'#9ccaff');
        const xy=pt(105,ca).split(' ');path(dot(+xy[0],+xy[1],4.5),INK);
      }else if(off){path(seg(A0,A1,ri,ro,10,10),q.rail);const xy=pt(105,ca).split(' ');if(!s.dead)path(dot(+xy[0],+xy[1],4.5),MUTE);}
      else{const a=fA(f),lo=Math.min(a,ca),hi=Math.max(a,ca);
        const work=(d.mode==='heat'?a>ca:a<ca)&&hi-lo>g;
        if(work){const up=a>ca;path(seg(A0,up?lo-2:lo-g,ri,ro,10,3),q.rail);path(seg(up?lo+2:lo+g,up?hi-g:hi-2,ri,ro,3,3),q.hi);path(seg(up?hi+g:hi+2,A1,ri,ro,3,10),q.rail);}
        else{path(seg(A0,a-g,ri,ro,10,3),q.rail);path(seg(a+g,A1,ri,ro,3,10),q.rail);const xy=pt(105,ca).split(' ');if(Math.abs(a-ca)>g+3)path(dot(+xy[0],+xy[1],4.5),MUTE);}
        path(hd(a),'#fff');}
    }else if(off){path(seg(A0,A1,ri,ro,10,10),q.rail);if(!s.dead&&f>0){const xy=pt(105,fA(f)).split(' ');path(dot(+xy[0],+xy[1],3.5),MUTE);}}
    else{const a=fA(f);
      if(moving){const r=fA(real),lo=Math.min(a,r),hi=Math.max(a,r),up=a>r;
        path(seg(A0,up?lo-1:lo-g,ri,ro,10,3),q.hi);path(seg(up?lo+2:lo+g,up?hi-g:hi-1,ri,ro,3,3),up?q.mid:q.hi,up?1:.45);path(seg(up?hi+g:hi+2,A1,ri,ro,3,10),q.rail);}
      else{path(seg(A0,a-g,ri,ro,10,3),q.hi);path(seg(a+g,A1,ri,ro,3,10),q.rail);if(d.step)for(let j=1;j*d.step<99;j++){const x=fA(j*d.step/100);if(Math.abs(x-a)>g+3){const xy=pt(105,x).split(' ');path(dot(+xy[0],+xy[1],2.5),x<a?q.on:q.hi);}}if(a<A1-13){const xy=pt(105,A1-5.4).split(' ');path(dot(+xy[0],+xy[1],2.5),q.hi);}}
      path(hd(a),'#fff');}
    const nz=size(d.name,138,16,15,14); // the widths are what fits inside the ring at each height
    if(wide(d.name,nz)>138){const [a,b,z]=two(d.name,113,143,15,14,13);text(a,120,60,z,INK,600);text(b,120,60+z+3,z,INK,600);}
    else{if(d.room){const rz=size(d.room,100,14,13,12);text(cut(d.room,100,rz),120,53,rz,MUTE,500);}else icon(NAME[d.type]||'cog',120,45,20,off?MUTE:q.hi);text(d.name,120,73,nz,INK,600);}
    const low=lowOn||s.dead,zz=low&&wide(d.name,nz)>138?Math.min(sz,58):sz; // a two-line name needs the room
    if(big)text(big,120,low?138-(70-zz)*.3+(zz<sz?2:0):148-(70-zz)*.3,zz,off?MUTE:INK,wt,wd,unit);
    if(s.dead){icon('nowifi',120,118,40,MUTE);}
    if(note&&(ct.id!=='color'||s.noteBad))text(note,120,low?163:172,15,s.noteBad?ERR:MUTE,s.noteBad?600:500);
    controls();pager();return done();
  }

  if(k==='fill'){
    const y=n1(240-240*f),yr=n1(240-240*real);let base=q.rail,lit=q.hi,litInk=q.on,baseInk=q.hi;
    if(off){base='#1e1f20';lit='#282a2c';litInk=INK;baseInk=INK;}
    path(dot(120,120,120),base);
    if(ct.id==='warm'||ct.id==='color'){
      path(dot(120,120,120),ct.id==='warm'?kelvin(v):hue(v));baseInk='#131314';
    }else if(d.type==='climate'&&!off){
      const yc=n1(240-240*clamp((d.now-tmin(d))/(tmax(d)-tmin(d)),0,1));path(`M0 ${Math.min(y,yc)}H240V240H0Z`,q.box);if(d.mode==='heat'||d.mode==='auto'){path(`M0 ${Math.max(y,yc)}H240V240H0Z`,q.hi);clip=`M0 ${Math.max(y,yc)}H240V240H0Z`;}else{path(`M0 ${yc}H240V240H0Z`,q.hi);clip=`M0 ${yc}H240V240H0Z`;}
      path(`M0 ${n1(y-2)}H240V${n1(y+2)}H0Z`,'#fff');
    }else if(d.type==='shade'){ // the fabric hangs from the top, so the picture matches the window
      const h=n1(240*(1-real));path(dot(120,120,120),off?lit:q.hi);path(`M0 0H240V${h}H0Z`,off?base:q.box);if(h>5)path(`M0 ${n1(h-5)}H240V${h}H0Z`,q.mid);clip=`M0 ${h}H240V240H0Z`;
      if(moving){const g2=n1(240*(1-f));path(`M0 ${n1(g2-1.5)}H240V${n1(g2+1.5)}H0Z`,'#fff');}
    }else{path(`M0 ${yr}H240V240H0Z`,lit);clip=`M0 ${yr}H240V240H0Z`;}
    let ny=lowOn?165:176;const edges=(clip.match(/^M0 ([\d.]+)/)||[]).slice(1).map(Number);if(d.type==='climate'&&!off)edges.push(y);if(off)edges.length=0;
    for(const e of edges)if(e>ny-13&&e<ny+5){ny=n1(e>=ny-5?e-(d.type==='shade'?10:5):e+15);break;}
    // the name steps clear of the fill's edge too, so the edge never cuts through small letters
    let ya=40,yb=62;const gap=d.type==='shade'?11:6;
    for(const e of edges){if(e>yb-14&&e<yb+gap){if(e>yb-6){const m=yb-(e-gap);yb-=m;ya-=m;}else yb=e+15;break;}if(e>ya-13&&e<ya+gap-1){ya=e>ya-6?e-gap+1:e+13;if(ya>yb-19)yb=ya+19;break;}}
    const put=(ink,L,T)=>{const nz=size(d.name,176,17,16,15);
      if(wide(d.name,nz)>176){const W=two(d.name,138,176,16,15,14);text(W[0],120,ya+2,W[2],ink,650,100,'',T);text(W[1],120,yb,W[2],ink,650,100,'',T);}
      else{if(d.room)text(cut(d.room,138,14),120,ya,14,ink,500,100,'',T);else icon(NAME[d.type]||'cog',120,ya-6,20,ink,L);text(d.name,120,yb,nz,ink,650,100,'',T);}
      if(big)text(big,120,lowOn?140:148,sz,ink,wt,wd,unit,T);
      if(note&&(ct.id!=='color'||s.noteBad))text(note,120,ny,15,ink,s.noteBad?800:600,100,'',T);};
    put(baseInk);if(clip){const I=[],T=[];put(litInk,I,T);I.forEach(e=>c.push({...e,ic:true}));T.forEach(e=>c.push({...e,tx:true}));}
    if(s.dead)icon('nowifi',120,118,40,MUTE);
    controls('#c4c7c5','#131314',off?'#37393b':q.box,q.hi);
    if(D.n>1){const M=Math.min(D.n,7);path(box(120-((M-1)*9+20)/2,222,(M-1)*9+20,14,7),'#131314');}pager();return done();
  }

  /* shape */
  const low=lowOn,cy=low?102:122,g=s.noteBad?Math.max(f,.9):f;let ink=q.on;
  if(ct.id==='warm'||ct.id==='color'){path(blob(72,12,.05,s.rot||0,cy),ct.id==='warm'?kelvin(v):hue(v));ink='#131314';}
  else if(off){path(d.type==='climate'?blob(s.dead?58:68,8,.09,s.rot||0,cy):blob(52,12,.06,s.rot||0,cy),'#282a2c');ink=INK;}
  else if(d.type==='light'||d.type==='setting')path(blob(44+28*g,12,.06,s.rot||0,cy),q.hi);
  else if(d.type==='climate')path(blob(72,8,.09,s.rot||0,cy),q.hi);
  else if(d.type==='fan')path(blob(56+16*g,5,s.noteBad?.04:.1,s.rot||0,cy),q.hi);
  else if(d.type==='speaker')path(blob(50+22*g,6,s.noteBad?.04:.07,s.rot||0,cy),q.hi);
  else{const R=low?66:76,h=n1(cy-R+2*R*(1-real));path(squircle(R,cy),q.hi);path(squircle(R,cy,h),q.box);clip=`M0 ${h}H240V240H0Z`;}
  const base=cy+(note&&((!lamp&&d.type!=='setting')||ct.id==='warm'||s.noteBad)?14:20)-(60-sz)*.3;
  const put=(col,T)=>{if(big)text(big,120,base,lamp&&ct.id==='level'&&!off?(L===3?50:40+22*f):big==='Off'?38:sz,col,wt,wd,unit,T);
    if(note&&(!lamp||ct.id==='warm'||s.noteBad))text(note,120,cy+38,15,col,s.noteBad?800:600,100,'',T);};
  if(clip){const T=[];put(q.hi);put(q.on,T);T.forEach(e=>c.push({...e,tx:true}));}
  else if(s.dead){icon('nowifi',120,cy,36,MUTE);text('Unavailable',120,200,15,MUTE,500);}
  else put(ink);
  {const rm=d.room&&wide(d.room+'  '+d.name,15)<=262?d.room:'';arcs.push({r:rm?rm+'\u00a0\u00a0':'',t:cut(d.name,262-wide(rm,15),15),f:INK});}
  if(low){const w=(moving||s.confirm||play?68:ctls.length*36+6)+10;path(box(120-w/2,173,w,52,(moving||play&&d.playing)&&!s.confirm?20:26),'#000');}
  controls();pager();return done();
}
function tone(d,ctl){if(d.type==='setting'||d.type==='scenes')return PAL.prim;if(d.type==='speaker')return d.playing&&d.on!==false?PAL.prim:PAL.off;if(d.type==='fan')return d.on===false?PAL.off:PAL.blue;if(d.type==='light')return d.on?PAL.amber:PAL.off;if(d.type==='shade')return PAL.blue;if(d.on===false||d.mode==='off')return PAL.off;if(d.mode==='cool'||ctl==='high')return PAL.cool;return PAL.heat;}
// one line for a room, and the device it stands for in the list
function roomRow(R){if(R.fav)return{t:R.name,u:'',ic:'star',pal:'prim'};const L=R.devs.filter(d=>d.type==='light'),on=L.filter(d=>d.on).length,c=R.devs.find(d=>d.type==='climate');
  if(L.length)return{t:R.name,u:on?on+(on>1?' lights on':' light on'):'Lights off',ic:'bulb',pal:on?'amber':'off'};
  if(c)return{t:R.name,u:c.now+'° now',ic:'thermo',pal:c.on===false?'off':c.mode==='cool'?'cool':'heat'};
  for(const [k,pal] of[['shade','blue'],['speaker','prim'],['fan','blue']]){const n=R.devs.filter(d=>d.type===k).length;if(n)return{t:R.name,u:n+' '+k+(n>1?'s':''),ic:k,pal};}
  return{t:R.name,u:'',ic:'color',pal:'prim'};}
const roomList=rooms=>rooms.map(roomRow).concat([{t:'Settings',u:'',ic:'cog',pal:'prim'}]);
const setList=c=>[{t:'Look',u:LOOKS[c.look][1],ic:'shape',pal:'prim'},{t:'Brightness',u:c.bright+'%',ic:'bright',pal:'prim'},{t:'Glow',u:GLOWS[c.glow][1],ic:'glow',pal:'prim'},{t:'Rest after',u:RESTS[c.rest][1],ic:'timer',pal:'prim'},{t:'Wake to',u:WAKES[c.wake][1],ic:'wake',pal:'prim'},{t:'Clock',u:CLOCKS[c.clock][1],ic:'clock',pal:'prim'},{t:'Connection',u:'Connected',ic:'wifi',pal:'prim'},{t:'Restart',u:'',ic:'restart',pal:'prim'}];
