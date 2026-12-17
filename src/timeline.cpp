#include "timeline.h"

#include <QVariantMap>

#include <algorithm>
#include <cmath>
#include <utility>

QVariantList Timeline::clipList() const {
    if (m_clipListValid)
        return m_cachedClipList;
    QVariantList result;
    result.reserve(m_clips.size());
    double start = 0.0;
    for (const edit::Clip &clip : m_clips) {
        result.append(QVariantMap{{QStringLiteral("source"), clip.source},
                                  {QStringLiteral("in"), clip.in},
                                  {QStringLiteral("out"), clip.out},
                                  {QStringLiteral("start"), start},
                                  {QStringLiteral("end"), start + clip.length()}});
        start += clip.length();
    }
    m_cachedClipList = std::move(result);
    m_clipListValid = true;
    return m_cachedClipList;
}

void Timeline::notifyClipsChanged() {
    m_clipListValid = false;
    m_cachedClipList.clear();
    clearSelection();
    emit changed();
}

bool Timeline::unexported() const {
    return !m_clips.isEmpty() && !edit::untouched(m_clips, m_sourceDurations.value(0))
        && edit::merged(m_clips) != m_exported;
}

void Timeline::reset(double duration) {
    duration = std::max(0.0, duration);
    m_sourceDurations = {duration};
    m_clips = duration > 0.0 ? edit::Clips{{0, 0.0, duration}} : edit::Clips{};
    m_exported.clear();
    m_undo.clear();
    m_redo.clear();
    m_gesture = false;
    clearClipboard();
    notifyClipsChanged();
}

void Timeline::restore(const QList<double> &sourceDurations, const edit::Clips &clips) {
    m_sourceDurations = sourceDurations;
    m_clips = clips;
    m_exported.clear();
    m_undo.clear();
    m_redo.clear();
    m_gesture = false;
    clearClipboard();
    notifyClipsChanged();
}

int Timeline::addSource(double duration, double t) {
    m_sourceDurations.append(std::max(0.0, duration));
    const int source = m_sourceDurations.size() - 1;
    edit::Clips next = m_clips;
    next.insert(m_clips.isEmpty() ? 0 : clipAt(t) + 1, {source, 0.0, m_sourceDurations.last()});
    apply(next);
    return source;
}

void Timeline::markExported(const edit::Clips &clips) {
    m_exported = edit::merged(clips);
    emit changed();
}

void Timeline::apply(const edit::Clips &next) {
    if (next == m_clips || next.isEmpty())
        return;
    if (!m_gesture || !m_gestureRecorded) {
        m_undo.append(m_clips);
        m_redo.clear();
        m_gestureRecorded = m_gesture;
    }
    m_clips = next;
    notifyClipsChanged();
}

int Timeline::clipAt(double t) const {
    double end = 0.0;
    for (int i = 0; i < m_clips.size(); ++i) {
        end += m_clips[i].length();
        if (t < end)
            return i;
    }
    return m_clips.size() - 1;
}

double Timeline::clipStart(int index) const {
    double start = 0.0;
    for (int i = 0; i < index && i < m_clips.size(); ++i)
        start += m_clips[i].length();
    return start;
}

double Timeline::edgeFrom(double t, int direction) const {
    double target = direction > 0 ? duration() : 0.0;
    double edge = 0.0;
    for (int i = 0; i <= m_clips.size(); ++i) {
        if (direction > 0 && edge > t + 0.01)
            return edge;
        if (direction < 0 && edge < t - 0.01)
            target = edge;
        if (i < m_clips.size())
            edge += m_clips[i].length();
    }
    return target;
}

bool Timeline::canJoin(int index) const {
    // The same test playback and export use, so a handle dragged onto its
    // neighbour's edge, a hair off from float arithmetic, can still join.
    return continues(index);
}

bool Timeline::continues(int index) const {
    return index >= 0 && index + 1 < m_clips.size()
        && edit::continues(m_clips[index], m_clips[index + 1]);
}

void Timeline::split(double t) {
    const int i = clipAt(t);
    if (i < 0)
        return;
    const edit::Clip clip = m_clips[i];
    const double at = clip.in + (t - clipStart(i));
    if (at - clip.in < edit::minimumClip || clip.out - at < edit::minimumClip)
        return;
    edit::Clips next = m_clips;
    next[i].out = at;
    next.insert(i + 1, {clip.source, at, clip.out});
    apply(next);
}

void Timeline::setClip(int index, double in, double out) {
    if (index < 0 || index >= m_clips.size())
        return;
    const double sourceEnd = m_sourceDurations.value(m_clips[index].source);
    in = std::clamp(in, 0.0, sourceEnd);
    out = std::clamp(out, 0.0, sourceEnd);
    if (out - in < edit::minimumClip)
        return;
    edit::Clips next = m_clips;
    next[index].in = in;
    next[index].out = out;
    apply(next);
}

void Timeline::moveEdge(int index, bool start, double sourceTime) {
    if (index < 0 || index >= m_clips.size())
        return;
    const edit::Clip clip = m_clips[index];
    // Whether b picks up later in a's video, sharing its stretch of the
    // timeline: within a millisecond, as playback carries on.
    const auto carriesOn = [](const edit::Clip &a, const edit::Clip &b) {
        return a.source == b.source && b.in > a.out - 0.001;
    };
    if (start) {
        if (index > 0 && carriesOn(m_clips[index - 1], clip))
            sourceTime = std::max(sourceTime, m_clips[index - 1].out);
        setClip(index, std::min(sourceTime, clip.out - edit::minimumClip), clip.out);
    } else {
        if (index + 1 < m_clips.size() && carriesOn(clip, m_clips[index + 1]))
            sourceTime = std::min(sourceTime, m_clips[index + 1].in);
        setClip(index, clip.in, std::max(sourceTime, clip.in + edit::minimumClip));
    }
}

void Timeline::trimTo(double t, bool start) {
    const int i = clipAt(t);
    if (i < 0)
        return;
    const double at = m_clips[i].in + (t - clipStart(i));
    if (start)
        setClip(i, at, m_clips[i].out);
    else
        setClip(i, m_clips[i].in, at);
}

QList<int> Timeline::validIndices(QList<int> indices) const {
    indices.removeIf([this](int i) { return !validIndex(i); });
    std::sort(indices.begin(), indices.end());
    indices.erase(std::unique(indices.begin(), indices.end()), indices.end());
    return indices;
}

void Timeline::updateSelection(QList<int> indices) {
    if (indices == m_selection)
        return;
    m_selection = std::move(indices);
    emit selectionChanged();
}

void Timeline::setSelection(QList<int> indices) {
    m_anchor = -1;
    updateSelection(validIndices(std::move(indices)));
}

void Timeline::clearSelection() {
    m_anchor = -1;
    updateSelection({});
}

void Timeline::toggleSelected(int index, int implicitIndex) {
    if (!validIndex(index))
        return;
    auto next = m_selection;
    if (next.isEmpty() && validIndex(implicitIndex))
        next.append(implicitIndex);
    auto at = std::lower_bound(next.cbegin(), next.cend(), index);
    if (at != next.cend() && *at == index)
        next.erase(at);
    else
        next.insert(at, index);
    m_anchor = index;
    updateSelection(std::move(next));
}

void Timeline::selectRange(int index, int implicitIndex) {
    if (!validIndex(index))
        return;
    if (!validIndex(m_anchor))
        m_anchor = validIndex(implicitIndex) ? implicitIndex : index;
    QList<int> next;
    next.reserve(std::abs(m_anchor - index) + 1);
    for (int i = std::min(m_anchor, index); i <= std::max(m_anchor, index); ++i)
        next.append(i);
    updateSelection(std::move(next));
}

QList<int> Timeline::targetsAt(double t) const {
    if (!m_selection.isEmpty())
        return m_selection;
    const int index = clipAt(t);
    return index < 0 ? QList<int>{} : QList<int>{index};
}

void Timeline::clearClipboard() {
    if (m_clipboard.isEmpty())
        return;
    m_clipboard.clear();
    emit clipboardChanged();
}

bool Timeline::cutClips(const QList<int> &indices) {
    return removeTargets(indices, true);
}

bool Timeline::removeClips(const QList<int> &indices) {
    return removeTargets(indices, false);
}

bool Timeline::removeTargets(const QList<int> &indices, bool cut) {
    const auto targets = validIndices(indices);
    if (m_gesture || targets.isEmpty() || targets.size() == m_clips.size())
        return false;

    // Build the remainder once instead of shifting the list on every removal.
    edit::Clips next, removed;
    next.reserve(m_clips.size() - targets.size());
    if (cut)
        removed.reserve(targets.size());
    auto target = targets.cbegin();
    for (int i = 0; i < m_clips.size(); ++i) {
        if (target != targets.cend() && *target == i) {
            if (cut)
                removed.append(std::as_const(m_clips)[i]);
            ++target;
        } else {
            next.append(std::as_const(m_clips)[i]);
        }
    }
    if (cut)
        m_clipboard = std::move(removed);
    apply(next);
    if (cut)
        emit clipboardChanged();
    return true;
}

int Timeline::paste(double t, bool before) {
    if (m_gesture || m_clipboard.isEmpty() || m_clips.isEmpty())
        return -1;
    for (const auto &clip : std::as_const(m_clipboard)) {
        if (clip.source < 0 || clip.source >= m_sourceDurations.size()
                || !std::isfinite(clip.in) || !std::isfinite(clip.out)
                || clip.in < 0.0 || clip.out <= clip.in
                || clip.out > std::as_const(m_sourceDurations)[clip.source]) {
            clearClipboard();
            return -1;
        }
    }
    const int first = m_selection.isEmpty() ? clipAt(t) + (before ? 0 : 1)
        : before ? m_selection.first() : m_selection.last() + 1;
    edit::Clips next;
    next.reserve(m_clips.size() + m_clipboard.size());
    for (int i = 0; i < first; ++i)
        next.append(std::as_const(m_clips)[i]);
    next.append(m_clipboard);
    for (qsizetype i = first; i < m_clips.size(); ++i)
        next.append(std::as_const(m_clips)[i]);

    QList<int> selected;
    selected.reserve(m_clipboard.size());
    for (int i = 0; i < m_clipboard.size(); ++i)
        selected.append(first + i);
    apply(next);
    m_anchor = first;
    updateSelection(std::move(selected));
    return first;
}

void Timeline::removeClip(int index) {
    if (index < 0 || index >= m_clips.size() || m_clips.size() < 2)
        return;
    edit::Clips next = m_clips;
    next.removeAt(index);
    apply(next);
}

void Timeline::removeAt(double t) {
    removeClip(clipAt(t));
}

void Timeline::moveClip(int from, int to) {
    if (from < 0 || from >= m_clips.size() || to < 0 || to >= m_clips.size())
        return;
    edit::Clips next = m_clips;
    next.move(from, to);
    apply(next);
}

void Timeline::joinClips(int index) {
    if (!canJoin(index))
        return;
    edit::Clips next = m_clips;
    next[index].out = next[index + 1].out;
    next.removeAt(index + 1);
    apply(next);
}

void Timeline::beginGesture() {
    if (m_clips.isEmpty())
        return;
    m_gesture = true;
    m_gestureRecorded = false;
}

void Timeline::endGesture() {
    m_gesture = false;
}

void Timeline::undo() {
    if (m_gesture || m_undo.isEmpty())
        return;
    m_redo.append(m_clips);
    m_clips = m_undo.takeLast();
    notifyClipsChanged();
}

void Timeline::redo() {
    if (m_gesture || m_redo.isEmpty())
        return;
    m_undo.append(m_clips);
    m_clips = m_redo.takeLast();
    notifyClipsChanged();
}
