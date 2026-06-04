/*
 * Copyright (C) 2026 The Android Open Source Project
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */
package google.sdv.gateway.client;

import android.annotation.Hide;

import androidx.annotation.IntDef;

import java.lang.annotation.Retention;
import java.lang.annotation.RetentionPolicy;

/** Listener for receiving notifications about channel availability */
public interface ChannelAvailabilityListener {

    @Hide
    @Retention(RetentionPolicy.SOURCE)
    @IntDef({AVAILABLE, UNAVAILABLE})
    @interface ChannelAvailabilityEvent {}

    /** The channel is available. */
    int AVAILABLE = 1;

    /** The channel is unavailable. */
    int UNAVAILABLE = 2;

    /**
     * Notifies of an event type for the channel
     *
     * @param channelName The name of the channel.
     * @param event The availability event (AVAILABLE or UNAVAILABLE).
     */
    void onChannelAvailabilityChanged(String channelName, @ChannelAvailabilityEvent int event);
}
