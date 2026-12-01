import yt_dlp
from youtube_transcript_api import YouTubeTranscriptApi
import os
import time

playlist_url = "https://www.youtube.com/playlist?list=PLvv0ScY6vfd8j-tlhYVPYgiIyXduu6m-L"

folder_name = "playlist_transcripts"
os.makedirs(folder_name, exist_ok=True)

ydl_opts = {'quiet': True, 'extract_flat': True}

with yt_dlp.YoutubeDL(ydl_opts) as ydl:
    info = ydl.extract_info(playlist_url, download=False)
    playlist_title = info.get('title', 'Unknown Playlist')
    entries = info.get('entries', [])

print(f"Downloading transcripts for: {playlist_title}")

ytt = YouTubeTranscriptApi()

for entry in entries:
    video_id = entry.get('id')
    video_title = entry.get('title', video_id)
    safe_title = "".join([c for c in video_title if c.isalnum() or c in (' ', '.', '_')]).rstrip()
    file_path = os.path.join(folder_name, f"{safe_title}.txt")

    if os.path.exists(file_path):
        print(f"⏭️  {video_title}")
        continue

    try:
        transcript = ytt.fetch(video_id)
        with open(file_path, "w", encoding="utf-8") as f:
            for snippet in transcript:
                f.write(f"{snippet.text}\n")
        print(f"✅ {video_title}")
    except Exception as e:
        print(f"❌ {video_title}: {e}")
    time.sleep(3)
