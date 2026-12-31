#!/usr/bin/env python3
"""Cold Gold: puts the trailer and the gameplay video on YouTube with the texts of docs/store/youtube.json.

  python tools/youtube_upload.py CLIENT_SECRET.json [trailer] [gameplay] [--private]

YouTube Data API v3, OAuth as an installed app: Chrome opens Google's sign-in, and the channel's owner approves it by hand.
The sign-in is kept in memory only, so every run asks once. Nothing is uploaded unless the account's channel is CHANNEL. The
trailer notifies the subscribers, the gameplay video does not. The videos and thumbnails come from work/video (made by
tools/trailer.py and tools/store_card.py); the ids go to work/video/youtube_ids.json, and what stands there is not
uploaded a second time. After DokoCount's tools/video/upload_youtube.py.
"""
import argparse
import json
import sys
import webbrowser
from pathlib import Path

from google_auth_oauthlib.flow import InstalledAppFlow
from googleapiclient.discovery import build
from googleapiclient.http import MediaFileUpload

ROOT = Path(__file__).resolve().parent.parent
VIDEO = ROOT / "work" / "video"
IDS = VIDEO / "youtube_ids.json"
CHANNEL = "reneweller-coding"
GAMING = "20"
SCOPES = ["https://www.googleapis.com/auth/youtube.upload", "https://www.googleapis.com/auth/youtube"]
CHROME = [Path(p) / "Google/Chrome/Application/chrome.exe" for p in ("C:/Program Files", "C:/Program Files (x86)")]


def sign_in(secret):
    """The API client after the owner's sign-in in the browser; ends the program on another channel."""
    browser = None   # the standard one
    for chrome in CHROME:
        if chrome.exists():
            browser = "chrome-window"
            webbrowser.register(browser, None, webbrowser.BackgroundBrowser(str(chrome)))
    flow = InstalledAppFlow.from_client_secrets_file(secret, SCOPES)
    print("waiting for the sign-in in the browser ...", flush=True)
    yt = build("youtube", "v3", credentials=flow.run_local_server(port=0, browser=browser, authorization_prompt_message="",
                                                                 prompt="select_account"))
    mine = [c["snippet"]["title"] for c in yt.channels().list(part="snippet", mine=True).execute().get("items", [])]
    if CHANNEL not in mine:
        sys.exit(f"signed in to {mine}, not to {CHANNEL}: nothing uploaded")
    print(f"signed in to {CHANNEL}", flush=True)
    return yt


def upload(yt, meta, language, notify, private):
    """One video with its thumbnail; returns its id."""
    body = {"snippet": {"title": meta["title"], "description": meta["description"], "tags": meta["tags"], "categoryId": GAMING,
                        "defaultLanguage": language, "defaultAudioLanguage": language},
            "status": {"privacyStatus": "private" if private else "public", "selfDeclaredMadeForKids": False, "embeddable": True}}
    media = MediaFileUpload(str(VIDEO / meta["file"]), mimetype="video/mp4", chunksize=16 << 20, resumable=True)
    request = yt.videos().insert(part="snippet,status", body=body, media_body=media, notifySubscribers=notify)
    response, told = None, 0
    while response is None:
        status, response = request.next_chunk(num_retries=5)
        if status and int(status.progress() * 100) >= told + 20:
            told = int(status.progress() * 100)
            print(f"  {meta['file']}: {told} %", flush=True)
    try:
        yt.thumbnails().set(videoId=response["id"], media_body=MediaFileUpload(str(VIDEO / meta["thumbnail"]), mimetype="image/jpeg")).execute()
    except Exception as e:   # the video is up all the same
        print("  thumbnail not set:", e)
    return response["id"]


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("secret")
    ap.add_argument("which", nargs="*", default=["trailer", "gameplay"])
    ap.add_argument("--private", action="store_true")
    args = ap.parse_args()
    texts = json.loads((ROOT / "docs" / "store" / "youtube.json").read_text(encoding="utf-8"))
    ids = json.loads(IDS.read_text(encoding="utf-8")) if IDS.exists() else {}
    todo = [n for n in args.which if n not in ids]
    for n in todo:
        for key in ("file", "thumbnail"):
            if not (VIDEO / texts["videos"][n][key]).is_file():
                sys.exit(f"missing: {VIDEO / texts['videos'][n][key]}")
    if todo:
        yt = sign_in(args.secret)
        for n in todo:
            ids[n] = upload(yt, texts["videos"][n], texts["language"], notify=(n == "trailer"), private=args.private)
            IDS.write_text(json.dumps(ids, indent=1), encoding="utf-8")
    for n in args.which:
        print(f"{n}: https://youtu.be/{ids[n]}", flush=True)


if __name__ == "__main__":
    main()
